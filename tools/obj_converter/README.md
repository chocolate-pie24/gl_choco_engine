<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# GLCE OBJ Converter

AI (ChatGPT) generated tool.

## Requirements

- Python 3.10 or later.
- ImageMagick 7 (the `magick` command in PATH) is required when an MTL
  references PNG textures. No third-party Python packages or virtual environment
  are required.
- On macOS with Homebrew, install once with `brew install imagemagick`.
  Verify installation with `magick -version`.
- Offline execution; GLCE does not depend on this tool at build time or runtime.

## Usage

Run from the GLCE repository root, for example:

```sh
python3 tools/obj_converter/convert.py \
    assets/brokenstoneslab_scene/original_assets/stone.obj \
    --scene brokenstoneslab_scene
```

The output directory is fixed to `output/` next to `convert.py`, regardless
of the current working directory. The input OBJ filename (without extension)
is used as the base resource name. The required `--scene` option specifies
the scene subdirectory relative to the GLCE asset root, not the output path.
Use simple ASCII names consisting of letters, digits, underscores, dots
and hyphens, starting with a letter, digit or underscore.

For an OBJ named `stone.obj` with all three texture maps, one invocation
generates the following files:

```text
tools/obj_converter/output/
  stone.tgeo
  stone.phong_mat
  stone.tmesh
  stone_diffuse.bmp
  stone_specular.bmp
  stone_normal.bmp
```

Inspect the files and copy them into their corresponding scene directories:
`.tgeo` to `geometries/`, `.phong_mat` to `materials/`, `.tmesh` to
`meshes/`, and `.bmp` files to `textures/`. The descriptor references
these destination subdirectories relative to the asset root.

The tool prepares the whole bundle before writing, refuses to overwrite
existing files, and attempts to remove files created by the current
invocation if writing fails. Move or remove previous output before
regenerating the same resource. Add `tools/obj_converter/output/` to the
repository's `.gitignore` if generated files are not to be tracked.

## Supported Input

- Triangulated OBJ faces with position, UV and normal indices (`v/vt/vn`).
- One referenced MTL file and one material used by the faces.
- The referenced MTL file and material must exist.
- Optional PNG texture references: `map_Kd`, `map_Ks`, and `norm`.
  Paths are relative to the MTL file. Explicitly referenced images must exist
  and must be valid PNG files. Map options and non-PNG formats are not supported.
- Normal maps must already use the GLCE tangent-space Y-axis convention.

## Textured Geometry

The output follows Version 1 of the GLCE Textured Geometry File Format.

- Positions and face winding are preserved.
- UV coordinates are converted from bottom-left to top-left origin using
  `v = 1 - v`.
- Vertices are indexed by position, UV, normal index and tangent handedness.
  UV and normal seams and mirrored UV orientations are not merged.
- Tangents are averaged using geometric corner-angle weights, then
  orthogonalized against the supplied vertex normals.
- Normals and tangents are normalized and quantized to signed normalized int8.

### Handedness Policy

The handedness sign is determined from the triangle's UV orientation relative
to its geometric winding. All three vertices of a triangle receive the same
sign, as required by the GLCE asset format.

On sharp geometry, a supplied vertex normal may be perpendicular to or face
against the geometric face normal. The converter reports the number of
affected triangles as a warning, preserves the supplied normal direction,
and still assigns handedness from the triangle's UV orientation. It does not
repair normals or modify the shape.

Degenerate geometry, degenerate UVs and undefined tangents are conversion
errors. The tangent generator is not an implementation of MikkTSpace.
Because the converter uses top-left UVs, the normal map must match the
resulting tangent-space convention. The tool does not implement baked-map
conversion between different tangent generators.

## Phong Material

The output follows Version 1 of the GLCE Phong Material File Format.

| MTL property | GLCE key | Required |
|---|---|---|
| Kd | diffuse | Yes |
| Ka | ambient | No |
| Ks | specular | No |
| Ns | shininess | No |

Missing optional fields are omitted so that the GLCE loader applies its
documented defaults. Explicit zero values are preserved. RGB components must
be finite and within [0, 1]; shininess must be a finite non-negative float.
Values are serialized as decimal representations that round-trip to binary32.
If a color cannot be represented within the native 31-character value limit
without further precision loss, conversion fails instead of silently rounding
it again.

Texture references are not stored in the material file. They are stored
in the mesh descriptor.

## Textures

Each explicitly specified PNG is converted by the external ImageMagick
command (invoked directly using Python's standard-library `subprocess`):

```sh
magick -regard-warnings PNG:input.png -alpha off -type TrueColor \
    -depth 8 -compress None BMP3:output.bmp
```

The converter captures the BMP data and verifies its GLCE-compatible
header and row sizes before writing the asset bundle. The result is
uncompressed 24-bit BMP with a 40-byte BITMAPINFOHEADER and BGR pixel data.
Alpha is not retained. No resizing, explicit color-space conversion or
channel inversion is performed. All three RGB8 Broken Stone Slab input
textures were verified to retain their dimensions, orientation and RGB pixel
values with this command. ImageMagick is not required if all maps are omitted.

GLCE UV V increases downwards. The normal map's positive Y must correspond
to this V direction. A map authored for the original bottom-left OBJ UV
basis may require its green channel to be inverted before conversion. This
is an input convention, not something the converter guesses from filenames.

For Broken Stone Slab, the selected `stone_low_Material_Normal.png` uses
the opposite green-channel orientation from `Material_Normal_OpenGL.png`.
The converter leaves the selected image unchanged. Pixel-level comparison
supports this orientation choice, but runtime rendering has not yet verified
the resulting normal-map appearance.

## Textured Mesh

The Version 1 descriptor contains the geometry and material references,
plus both reference fields for each explicitly specified texture. Omitted
texture maps are not written to the descriptor; GLCE resolves them to
white (diffuse/specular) and flat normal as specified by the file format.
An explicitly referenced missing or invalid texture is a conversion error,
not a request for a builtin default.

## Pending Features

- Multiple materials and material-based mesh splitting.

