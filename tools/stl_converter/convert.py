# SPDX-License-Identifier: MIT
# Copyright (c) 2026 chocolate-pie24
# AI(Chat GPT) Generated

"""GLCE STL converter: convert STL geometry to the native Untextured Geometry format."""

import argparse
import math
from pathlib import Path
import re
import struct
import sys


VERSION = 1
HEADER_FORMAT = "<HI58x"  # 64-byte header, zero-filled reserved region.
VERTEX_FORMAT = "<3f4b"
STL_TRIANGLE_FORMAT = "<12fH"
STL_HEADER_SIZE = 84
UINT32_MAX = (1 << 32) - 1


def numbers(fields, count, where):
    if len(fields) != count:
        raise ValueError(f"{where}: expected {count} numbers")
    result = tuple(float(field) for field in fields)
    if not all(math.isfinite(value) for value in result):
        raise ValueError(f"{where}: expected finite numbers")
    return result


def parse_ascii_stl(data):
    """Yield (normal, positions, where) from a single ASCII STL solid."""
    lines = (
        (number, line.split())
        for number, line in enumerate(data.decode("ascii").splitlines(), 1)
        if line.strip()
    )

    def expect(*keywords, number_count=0):
        line_number, fields = next(lines, (0, []))
        if not line_number:
            raise ValueError(f"ASCII STL: expected {' '.join(keywords)}, reached end of file")
        prefix = tuple(field.lower() for field in fields[:len(keywords)])
        if prefix != keywords or len(fields) != len(keywords) + number_count:
            raise ValueError(f"line {line_number}: expected {' '.join(keywords)}")
        return line_number, fields[len(keywords):]

    line_number, fields = next(lines, (0, []))
    if not fields or fields[0].lower() != "solid":
        raise ValueError("ASCII STL: expected solid")

    for line_number, fields in lines:
        if fields[0].lower() == "endsolid":
            if next(lines, None) is not None:
                raise ValueError("ASCII STL: unexpected data after endsolid")
            return

        where = f"line {line_number}"
        if tuple(field.lower() for field in fields[:2]) != ("facet", "normal"):
            raise ValueError(f"{where}: expected facet normal")
        normal = numbers(fields[2:], 3, where)

        expect("outer", "loop")
        positions = []
        for _ in range(3):
            vertex_line, values = expect("vertex", number_count=3)
            positions.append(numbers(values, 3, f"line {vertex_line}"))
        expect("endloop")
        expect("endfacet")
        yield normal, positions, where

    raise ValueError("ASCII STL: missing endsolid")


def parse_binary_stl(data):
    """Yield the geometric data in standard 50-byte binary STL records."""
    records = struct.iter_unpack(STL_TRIANGLE_FORMAT, memoryview(data)[STL_HEADER_SIZE:])
    for index, record in enumerate(records, 1):
        normal = record[0:3]
        positions = (record[3:6], record[6:9], record[9:12])
        yield normal, positions, f"triangle {index}", record[12]


def parse_stl(path):
    data = path.read_bytes()

    # A binary STL may start with the text "solid". Check its exact binary
    # length first rather than using the first word as the only discriminator.
    if len(data) >= STL_HEADER_SIZE:
        triangle_count = struct.unpack_from("<I", data, 80)[0]
        if len(data) == STL_HEADER_SIZE + struct.calcsize(STL_TRIANGLE_FORMAT) * triangle_count:
            if triangle_count > UINT32_MAX // 3:
                raise ValueError("STL vertex count exceeds uint32")
            return "binary", parse_binary_stl(data)

    first_word = data.lstrip().split(None, 1)[0:1]
    if first_word and first_word[0].lower() == b"solid":
        return "ASCII", (
            (normal, positions, where, 0)
            for normal, positions, where in parse_ascii_stl(data)
        )

    raise ValueError("invalid STL: expected ASCII solid or exact binary record size")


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
    return tuple(value / length for value in vector)


def quantize_snorm(vector):
    return tuple(round(value * 127.0) for value in vector)


def float32_position(position, where):
    """Check positions and perform binary32 rounding before geometry checks."""
    if not all(math.isfinite(value) for value in position):
        raise ValueError(f"{where}: non-finite vertex position")
    try:
        return struct.unpack("<3f", struct.pack("<3f", *position))
    except (OverflowError, struct.error) as error:
        raise ValueError(f"{where}: vertex position exceeds float32 range") from error


def build_ugeo(triangles):
    """Serialize non-indexed triangle data into Version 1 GLCE geometry."""
    data = bytearray(struct.calcsize(HEADER_FORMAT))
    triangle_count = 0
    zero_normals = 0
    inconsistent_normals = 0
    nonzero_attributes = 0

    for normal, positions, where, attributes in triangles:
        if triangle_count == UINT32_MAX // 3:
            raise ValueError("STL vertex count exceeds uint32")

        positions = tuple(float32_position(position, where) for position in positions)
        edge1 = subtract(positions[1], positions[0])
        edge2 = subtract(positions[2], positions[0])
        face_normal = normalize(cross(edge1, edge2), f"{where}: degenerate triangle")

        if not all(math.isfinite(value) for value in normal):
            raise ValueError(f"{where}: non-finite facet normal")

        # Preserve the STL facet normal direction when supplied. A zero normal
        # carries no direction; derive it from the triangle's preserved winding.
        if all(value == 0.0 for value in normal):
            normal = face_normal
            zero_normals += 1
        else:
            # Scale before normalization to avoid overflow from large ASCII
            # normal values. No normal direction or winding is repaired.
            scale = max(abs(value) for value in normal)
            normal = normalize(tuple(value / scale for value in normal), where)
            if dot(normal, face_normal) <= 0.0:
                inconsistent_normals += 1

        if attributes:
            nonzero_attributes += 1

        packed_normal = quantize_snorm(normal)
        for position in positions:
            data.extend(struct.pack(VERTEX_FORMAT, *position, *packed_normal, 0))
        triangle_count += 1

    if triangle_count == 0:
        raise ValueError("STL contains no triangles")

    vertex_count = triangle_count * 3
    struct.pack_into(HEADER_FORMAT, data, 0, VERSION, vertex_count)
    return data, vertex_count, zero_normals, inconsistent_normals, nonzero_attributes


def asset_name(value, where):
    if not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", value):
        raise ValueError(f"{where}: invalid asset name: {value}")
    return value


def write_geometry(path, data):
    """Create a fresh geometry file; remove partial output on write failure."""
    path.parent.mkdir(exist_ok=True)
    file = path.open("xb")
    try:
        with file:
            file.write(data)
    except OSError:
        try:
            path.unlink()
        except OSError as error:
            print(f"Warning: could not remove partial output {path}: {error}",
                  file=sys.stderr)
        raise


def main():
    parser = argparse.ArgumentParser(
        description="Convert STL to GLCE Untextured Geometry (.ugeo)"
    )
    parser.add_argument("input", type=Path, help="Input STL path")
    args = parser.parse_args()

    try:
        if args.input.suffix.lower() != ".stl":
            raise ValueError("input filename must end with .stl")

        resource_name = asset_name(args.input.stem, "resource name")
        output_directory = Path(__file__).resolve().parent / "output"
        output_path = output_directory / f"{resource_name}.ugeo"

        if output_path.exists() or output_path.is_symlink():
            raise FileExistsError(f"output already exists: {output_path}")

        stl_format, triangles = parse_stl(args.input)
        geometry_data, vertex_count, zero_normals, inconsistent_normals, nonzero_attributes = (
            build_ugeo(triangles)
        )
        write_geometry(output_path, geometry_data)

        print(f"STL: {args.input} ({stl_format})")
        print(f"Triangles: {vertex_count // 3}")
        print(f"Output vertices: {vertex_count}")

        if zero_normals:
            print(
                f"Warning: {zero_normals} triangle(s) with zero facet normal "
                "use the geometric face normal.",
                file=sys.stderr,
            )
        if inconsistent_normals:
            print(
                f"Warning: {inconsistent_normals} triangle(s) have a facet normal "
                "perpendicular to or facing against the geometric face normal; "
                "the supplied direction and winding are preserved.",
                file=sys.stderr,
            )
        if nonzero_attributes:
            print(
                f"Warning: {nonzero_attributes} binary STL triangle(s) have a non-zero "
                "attribute field; attribute fields are ignored.",
                file=sys.stderr,
            )

        print(f"Output: {output_path} ({len(geometry_data)} bytes)")

    except (OSError, ValueError, OverflowError, struct.error) as error:
        print(f"Error: {error}", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main())
