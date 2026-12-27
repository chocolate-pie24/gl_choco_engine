# SPDX-License-Identifier: MIT
# Copyright (c) 2026 chocolate-pie24
# AI(Chat GPT) Generated

"""GLCE OBJ converter: generate a complete textured mesh asset bundle.

Initial scope:
    * Triangle faces with position, UV, and normal indices (all required).
    * Indexed vertices, with splits at UV/normal seams and mirrored UVs.
    * Angle-weighted tangents in GLCE top-left UV coordinates.
    * One MTL library and one material used by the faces.
    * Optional PNG textures are converted to 24-bit BMP using ImageMagick 7.
    * All generated assets are written to output/ next to this script.
"""

import argparse
import math
from pathlib import Path
import re
import struct
import subprocess
import sys


VERSION = 1
HEADER_FORMAT = "<HII54x"  # 64-byte header, zero-filled reserved region.
VERTEX_FORMAT = "<3f4b2f4b"
INDEX_FORMAT = "<I"

# MTL texture property, GLCE texture role.
TEXTURE_MAPS = (
    ("map_Kd", "diffuse"),
    ("map_Ks", "specular"),
    ("norm", "normal"),
)


def records(path):
    """Read non-empty OBJ/MTL records, removing comments."""
    with path.open("r", encoding="utf-8-sig") as file:
        for line_number, line in enumerate(file, 1):
            fields = line.split("#", 1)[0].split(maxsplit=1)
            if fields:
                key = fields[0]
                value = fields[1].strip() if len(fields) == 2 else ""
                yield line_number, key, value


def numbers(value, count, where):
    result = tuple(float(part) for part in value.split())
    if len(result) != count or not all(math.isfinite(x) for x in result):
        raise ValueError(f"{where}: expected {count} finite numbers")
    return result


def obj_index(value, count, where):
    """Convert an OBJ index (positive or negative) to a zero-based index."""
    index = int(value)
    if index == 0:
        raise ValueError(f"{where}: OBJ index must not be zero")

    index = index - 1 if index > 0 else count + index
    if not 0 <= index < count:
        raise ValueError(f"{where}: OBJ index out of range")
    return index


def parse_obj(path):
    positions = []
    normals = []
    tex_coords = []
    faces = []
    mtl_path = None
    material_name = None
    used_materials = set()

    for line_number, key, value in records(path):
        where = f"{path}:{line_number}"

        if key == "v":
            positions.append(numbers(value, 3, where))

        elif key == "vn":
            normals.append(numbers(value, 3, where))

        elif key == "vt":
            tex_coords.append(numbers(value, 2, where))

        elif key == "mtllib":
            if not value or mtl_path is not None:
                raise ValueError(f"{where}: expected one MTL library")
            mtl_path = path.parent / value

        elif key == "usemtl":
            if not value:
                raise ValueError(f"{where}: missing material name")
            material_name = value

        elif key == "f":
            corners = value.split()
            if len(corners) != 3:
                raise ValueError(f"{where}: only triangle faces are supported")
            if material_name is None:
                raise ValueError(f"{where}: face has no material")

            face = []
            for corner in corners:
                parts = corner.split("/")
                if len(parts) != 3 or not all(parts):
                    raise ValueError(f"{where}: expected v/vt/vn")

                position_index = obj_index(parts[0], len(positions), where)
                normal_index = obj_index(parts[2], len(normals), where)
                tex_coord_index = obj_index(parts[1], len(tex_coords), where)
                face.append((position_index, tex_coord_index, normal_index))

            faces.append(face)
            used_materials.add(material_name)

        elif key in ("o", "g", "s"):
            # Object/group/smoothing declarations do not affect this output.
            continue

        else:
            raise ValueError(f"{where}: unsupported OBJ record: {key}")

    if mtl_path is None:
        raise ValueError(f"{path}: missing mtllib")
    if not faces:
        raise ValueError(f"{path}: no triangle faces")
    if len(used_materials) != 1:
        raise ValueError(f"{path}: multiple materials are not supported yet")

    return positions, normals, tex_coords, faces, mtl_path, used_materials.pop()


def parse_mtl(path):
    materials = {}
    material = None

    for line_number, key, value in records(path):
        where = f"{path}:{line_number}"

        if key == "newmtl":
            if not value or value in materials:
                raise ValueError(f"{where}: missing or duplicate material name")
            material = {}
            materials[value] = material

        elif key in ("Ka", "Kd", "Ks", "Ns", "map_Kd", "map_Ks", "norm"):
            if material is None:
                raise ValueError(f"{where}: material property before newmtl")
            if key in material:
                raise ValueError(f"{where}: duplicate material property: {key}")

            if key in ("Ka", "Kd", "Ks"):
                material[key] = numbers(value, 3, where)
            elif key == "Ns":
                material[key] = numbers(value, 1, where)[0]
            else:
                if not value:
                    raise ValueError(f"{where}: missing texture reference")
                material[key] = value

        # Other MTL properties are not consumed by the supported output formats.

    return materials


def subtract(a, b):
    return tuple(x - y for x, y in zip(a, b))


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def normalize(vector, where):
    length = math.hypot(*vector)
    if length == 0.0 or not math.isfinite(length):
        raise ValueError(f"{where}: invalid or zero-length vector")
    return tuple(x / length for x in vector)


def orthogonalize(tangent, normal, where):
    projection = dot(tangent, normal)
    tangent = subtract(tangent, tuple(x * projection for x in normal))
    return normalize(tangent, where)


def quantize_snorm(vector):
    return tuple(round(x * 127.0) for x in vector)


def corner_angle(a, b):
    return math.atan2(math.hypot(*cross(a, b)), dot(a, b))


def build_tgeo(positions, normals, tex_coords, faces):
    """Build indexed geometry and generate tangents in GLCE UV coordinates.

    Input positions and face winding are preserved. GLCE uses top-left UVs,
    so OBJ V is replaced with 1 - V before tangent generation.
    Each triangle takes its handedness from the UV determinant relative to
    its geometric winding, ensuring all three corners have the same sign.
    Vertices with different position, UV, normal index or handedness do not
    share a tangent. Tangents are averaged using corner-angle weights and
    orthogonalized against the supplied vertex normal.

    This is a local tangent generator, not an implementation of MikkTSpace.
    Degenerate geometry/UVs and undefined tangents are rejected.
    """
    uv_top_left = [(u, 1.0 - v) for u, v in tex_coords]
    unit_normals = {}
    vertex_ids = {}
    vertices = []
    tangent_sums = []
    indices = []
    inconsistent_normal_faces = 0

    for face_number, face in enumerate(faces, 1):
        where = f"triangle {face_number}"
        points = [positions[p] for p, _, _ in face]
        uvs = [uv_top_left[t] for _, t, _ in face]

        edge1 = subtract(points[1], points[0])
        edge2 = subtract(points[2], points[0])
        face_normal = normalize(cross(edge1, edge2), where)
        du1, dv1 = subtract(uvs[1], uvs[0])
        du2, dv2 = subtract(uvs[2], uvs[0])
        determinant = du1 * dv2 - du2 * dv1
        uv_edge_product = math.hypot(du1, dv1) * math.hypot(du2, dv2)

        if (
            not math.isfinite(determinant)
            or not math.isfinite(uv_edge_product)
            or uv_edge_product == 0.0
            or abs(determinant) <= 1e-12 * uv_edge_product
        ):
            raise ValueError(f"{where}: degenerate UV coordinates")

        handedness = 127 if determinant > 0.0 else -127
        sign = 1.0 if handedness > 0 else -1.0

        # Equivalent in direction to (edge1 * dv2 - edge2 * dv1) / det.
        # The magnitude is discarded by normalization, so avoid division.
        triangle_tangent = normalize(
            tuple((a * dv2 - b * dv1) * sign for a, b in zip(edge1, edge2)),
            where,
        )

        inconsistent = False
        for corner, (p, t, n) in enumerate(face):
            if n not in unit_normals:
                unit_normals[n] = normalize(normals[n], where)
            normal = unit_normals[n]

            if dot(normal, face_normal) <= 0.0:
                inconsistent = True

            # The indices and triangle sign define GLCE vertex sharing.
            key = (p, t, n, handedness)
            if key not in vertex_ids:
                vertex_ids[key] = len(vertices)
                vertices.append(key)
                tangent_sums.append([0.0, 0.0, 0.0])

            index = vertex_ids[key]
            tangent = orthogonalize(triangle_tangent, normal, where)

            # Weight the contribution by the geometric corner angle.
            a = subtract(points[(corner + 1) % 3], points[corner])
            b = subtract(points[(corner + 2) % 3], points[corner])
            weight = corner_angle(a, b)
            for axis in range(3):
                tangent_sums[index][axis] += tangent[axis] * weight

            indices.append(index)

        if inconsistent:
            inconsistent_normal_faces += 1

    data = bytearray(
        struct.pack(HEADER_FORMAT, VERSION, len(vertices), len(indices))
    )

    for vertex_index, (p, t, n, handedness) in enumerate(vertices):
        normal = unit_normals[n]
        tangent = orthogonalize(
            tangent_sums[vertex_index], normal, f"vertex {vertex_index}"
        )
        data.extend(
            struct.pack(
                VERTEX_FORMAT,
                *positions[p],
                *quantize_snorm(normal),
                0,
                *uv_top_left[t],
                *quantize_snorm(tangent),
                handedness,
            )
        )

    for index in indices:
        data.extend(struct.pack(INDEX_FORMAT, index))

    return data, len(vertices), len(indices), inconsistent_normal_faces


def float32_text(value):
    """Return a compact decimal representation that round-trips to float32."""
    binary = struct.pack("<f", value)
    value = struct.unpack("<f", binary)[0]

    for precision in range(1, 10):
        text = format(value, f".{precision}g")
        try:
            if struct.pack("<f", float(text)) == binary:
                return text
        except OverflowError:
            continue

    raise ValueError("cannot represent float32 value")


def material_rgb_text(rgb, where):
    if not all(math.isfinite(x) and 0.0 <= x <= 1.0 for x in rgb):
        raise ValueError(f"{where}: RGB components must be in [0, 1]")

    fields = [float32_text(x) for x in rgb]
    text = "[" + ", ".join(fields) + "]"

    if len(text) > 31:
        # The native format limits each value to 31 characters.
        text = "[" + ",".join(fields) + "]"
    if len(text) > 31:
        raise ValueError(f"{where}: cannot represent RGB within 31 characters")

    return text


def build_phong_material(material, material_name):
    """Convert supported MTL properties to the GLCE ASCII material format."""
    if "Kd" not in material:
        raise ValueError(f"{material_name}: missing required Kd")

    lines = [f"version = {VERSION}"]

    for mtl_key, native_key in (
        ("Kd", "diffuse"),
        ("Ka", "ambient"),
        ("Ks", "specular"),
    ):
        if mtl_key in material:
            value = material_rgb_text(
                material[mtl_key], f"{material_name}: {mtl_key}"
            )
            lines.append(f"{native_key} = {value}")

    if "Ns" in material:
        value = material["Ns"]
        if not math.isfinite(value) or value < 0.0:
            raise ValueError(f"{material_name}: Ns must be non-negative and finite")
        lines.append(f"shininess = {float32_text(value)}")

    # Omitted optional fields are resolved by the native loader, not the tool.
    return ("\n".join(lines) + "\n").encode("ascii")


def asset_name(value, where):
    """Restrict generated resource names and scene names to simple ASCII names."""
    if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", value):
        raise ValueError(f"{where}: invalid asset name: {value}")
    return value


def texture_sources(material, mtl_path):
    sources = {}

    for mtl_key, role in TEXTURE_MAPS:
        if mtl_key not in material:
            continue

        reference = material[mtl_key]
        if reference.startswith("-"):
            raise ValueError(f"{mtl_path}: {mtl_key} options are not supported")

        path = mtl_path.parent / reference
        if path.suffix.lower() != ".png":
            raise ValueError(f"{mtl_path}: {mtl_key} must reference a PNG file")
        if not path.is_file():
            raise ValueError(f"{mtl_path}: referenced texture not found: {path}")

        sources[role] = path

    return sources


def validate_bmp24(data, path):
    """Verify the GLCE BMP subset at the external converter boundary."""
    if len(data) < 54:
        raise ValueError(f"{path}: truncated BMP output")

    signature, file_size, reserved1, reserved2, pixel_offset = struct.unpack_from(
        "<2sIHHI", data
    )
    dib_size, width, height, planes, bit_count, compression = struct.unpack_from(
        "<IiiHHI", data, 14
    )

    if (
        signature != b"BM"
        or file_size != len(data)
        or reserved1 != 0 or reserved2 != 0
        or not 54 <= pixel_offset < file_size
        or dib_size != 40
        or width <= 0 or height in (0, -2147483648)
        or planes != 1 or bit_count != 24 or compression != 0
    ):
        raise ValueError(f"{path}: ImageMagick output is not GLCE-compatible RGB24 BMP")

    row_size = (width * 3 + 3) & ~3
    if pixel_offset + row_size * abs(height) > file_size:
        raise ValueError(f"{path}: truncated BMP pixel data")


def build_bmp(path):
    """Use ImageMagick to produce uncompressed BMP3 (24-bit BGR).

    Input tangent-space normal maps must use the GLCE +Y convention
    (increasing top-left UV V). No explicit color-space transform or
    color-channel inversion is performed.
    """
    command = [
        "magick",
        "-regard-warnings",
        f"PNG:{path.resolve()}",
        "-alpha", "off",
        "-type", "TrueColor",
        "-depth", "8",
        "-compress", "None",
        "BMP3:-",
    ]

    try:
        result = subprocess.run(command, capture_output=True, check=True)
    except FileNotFoundError as error:
        raise ValueError(
            "ImageMagick 7 is required for texture conversion; "
            "install it and make sure the magick command is in PATH"
        ) from error
    except subprocess.CalledProcessError as error:
        detail = error.stderr.decode("utf-8", errors="replace").strip()
        raise ValueError(
            f"{path}: ImageMagick conversion failed (exit {error.returncode}): {detail}"
        ) from error

    validate_bmp24(result.stdout, path)
    return result.stdout


def build_tmesh(scene, resource_name, texture_names):
    """Serialize the Version 1 mesh descriptor, relative to the asset root."""
    lines = [
        f"version = {VERSION}",
        f"geometry_subdirectory = {scene}/geometries",
        f"geometry_resource_name = {resource_name}",
        f"material_subdirectory = {scene}/materials",
        f"material_resource_name = {resource_name}",
    ]

    for _, role in TEXTURE_MAPS:
        if role in texture_names:
            lines.append(f"{role}_subdirectory = {scene}/textures")
            lines.append(f"{role}_resource_name = {texture_names[role]}")

    return ("\n".join(lines) + "\n").encode("ascii")


def check_output_paths(output_directory, filenames):
    # Also reject dangling symlinks, which exclusive creation cannot replace.
    for filename in filenames:
        path = output_directory / filename
        if path.exists() or path.is_symlink():
            raise FileExistsError(f"output already exists: {path}")


def write_assets(output_directory, assets):
    """Write fresh files only; remove this invocation's partial files on I/O error."""
    output_directory.mkdir(exist_ok=True)
    check_output_paths(output_directory, assets)
    created = []

    try:
        for filename, data in assets.items():
            path = output_directory / filename
            with path.open("xb") as file:
                created.append(path)
                file.write(data)
    except OSError:
        for path in created:
            try:
                path.unlink()
            except OSError as error:
                print(f"Warning: could not remove partial output {path}: {error}",
                      file=sys.stderr)
        raise


def main():
    parser = argparse.ArgumentParser(
        description="Convert OBJ/MTL to a complete GLCE textured mesh asset"
    )
    parser.add_argument("input", type=Path, help="Input OBJ path")
    parser.add_argument(
        "--scene", required=True, help="Scene directory name relative to asset root"
    )
    args = parser.parse_args()

    try:
        if args.input.suffix.lower() != ".obj":
            raise ValueError("input filename must end with .obj")

        scene = asset_name(args.scene, "scene")
        resource_name = asset_name(args.input.stem, "resource name")
        output_directory = Path(__file__).resolve().parent / "output"

        positions, normals, tex_coords, faces, mtl_path, material_name = (
            parse_obj(args.input)
        )
        materials = parse_mtl(mtl_path)
        if material_name not in materials:
            raise ValueError(f"{mtl_path}: undefined material: {material_name}")
        material = materials[material_name]

        sources = texture_sources(material, mtl_path)
        texture_names = {role: f"{resource_name}_{role}" for role in sources}
        geometry_name = f"{resource_name}.tgeo"
        material_filename = f"{resource_name}.phong_mat"
        mesh_name = f"{resource_name}.tmesh"
        filenames = [
            geometry_name,
            material_filename,
            mesh_name,
            *(f"{name}.bmp" for name in texture_names.values()),
        ]
        check_output_paths(output_directory, filenames)

        # Prepare the complete asset bundle before creating any output file.
        material_data = build_phong_material(material, material_name)
        geometry_data, vertex_count, index_count, inconsistent_normal_faces = build_tgeo(
            positions, normals, tex_coords, faces
        )
        assets = {
            geometry_name: geometry_data,
            material_filename: material_data,
            mesh_name: build_tmesh(scene, resource_name, texture_names),
        }

        for role, source in sources.items():
            assets[f"{texture_names[role]}.bmp"] = build_bmp(source)

        write_assets(output_directory, assets)

        print(f"OBJ: {args.input}")
        print(f"MTL: {mtl_path}")
        print(f"Material: {material_name}")
        print(f"Scene: {scene}")
        print(f"Triangles: {len(faces)}")
        print(f"Output vertices: {vertex_count}")
        print(f"Output indices: {index_count}")
        if inconsistent_normal_faces:
            print(
                f"Warning: {inconsistent_normal_faces} triangle(s) have a vertex "
                "normal perpendicular to or facing against the geometric face normal; "
                "handedness follows the face UV orientation.",
                file=sys.stderr,
            )
        for filename, data in assets.items():
            print(f"Output: {output_directory / filename} ({len(data)} bytes)")

    except (OSError, ValueError, OverflowError, struct.error) as error:
        print(f"Error: {error}", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main())
