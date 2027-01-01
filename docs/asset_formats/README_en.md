<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# GLCE Asset File Formats

Last updated: 2027-01-02

## 1. Purpose and Scope

This directory defines the external specifications for the asset file formats accepted by GLCE. Its goal is to enable developers to create asset generation tools without knowing GLCE's internal implementation.

| Format | Extension | Representation | Documentation |
|---|---|---|---|
| Untextured Geometry | `.ugeo` | Binary | [Specification](untextured_geometry_en.md) |
| Textured Geometry | `.tgeo` | Binary | [Specification](textured_geometry_en.md) |
| UI Geometry | `.ui_geom` | ASCII | [Specification](ui_geometry_en.md) |
| Phong Material | `.phong_mat` | ASCII | [Specification](phong_material_en.md) |
| Untextured Mesh | `.umesh` | ASCII | [Specification](untextured_mesh_en.md) |
| Textured Mesh | `.tmesh` | ASCII | [Specification](textured_mesh_en.md) |
| Untextured Model | `.umesh_model` | ASCII (section-based) | [Specification](untextured_model_en.md) |
| BMP | `.bmp` | Binary | [Supported subset](bmp_en.md) |

GLCE provides conversion tools for generating native assets.

- [OBJ Converter](../../tools/obj_converter/README.md)
- [STL Converter](../../tools/stl_converter/README.md)

## 2. Common Binary Representation

- 1 byte = 8 bits. Multibyte integers and floating-point values are little-endian.
- `uint16` is a 2-byte unsigned integer, `uint32` is a 4-byte unsigned integer, `uint8` is a 1-byte unsigned integer, `int8` is a 1-byte signed two's-complement integer, and `float32` is IEEE 754 binary32.
- Offsets are zero-based and expressed in bytes. Implicit padding, C ABI-dependent struct layouts, pointers, and GPU IDs are not stored.
- Native binary geometry files begin with `uint16 version` and use Version 1. They do not contain a magic number. The file extension identifies the format.
- Native binary geometry files (.tgeo and .ugeo) have a fixed 64-byte header. Data begins at file offset 64. The header includes a reserved byte region for future extensions. Asset generation tools must fill all reserved bytes with zero. Assigning new fields to the reserved region requires a new format version.
- Unsupported versions, truncated files, trailing data, and inconsistencies between counts and data sizes are not accepted. Runtime capacity limits are separate from the representable ranges of the file format.

BMP files follow their individual specification.

## 3. Common ASCII Key/Value Syntax

This key/value syntax applies to Version 1 of GLCE's native ASCII formats (UI Geometry, Phong Material, Mesh, and Model). The first three use flat key/value files; the Model format additionally uses explicitly delimited sections.

- Each key/value logical line contains one `key = value` pair. Blank lines and lines beginning with `#` after any leading spaces or tabs are ignored.
- Each key/value line contains exactly one `=`. Spaces and tabs around keys and values are allowed. Whitespace within keys, tabs within values, and inline comments are not allowed. Whether spaces within values are allowed depends on the field.
- Keys are case-sensitive and may appear in any order within their applicable scope (the flat file, top level, or an individual section). Unknown keys, duplicate keys in the same scope, missing required keys, and empty values are rejected.
- `version = 1` is required. Unsupported versions are not accepted.
- The maximum key and value lengths accepted by GLCE are implementation limits, separate from the file format specification.

Model files have a top-level version and separate coordinate and mesh binding sections. See the [Untextured Model specification](untextured_model_en.md) for its section delimiters, coordinate hierarchy, transforms and required/optional fields. No Textured Model file format is specified here.

## 4. Asset Layout and References

The application determines the asset root. Scene-specific assets are organized by scene and must not reference other scenes. When the same asset is used by another scene, a copy is placed in that scene. Engine assets, such as shaders, are exempt from the scene-based layout convention.

```text
assets/
  sample_robot_scene/
    geometries/
    materials/
    meshes/
    models/
  test_scene/
    geometries/
    materials/
    meshes/
    textures/
  shaders/
```

The following information is used to reference an asset.

| Item | Definition |
|---|---|
| Asset Root | The directory serving as the reference base for assets. It is determined by the application. |
| Subdirectory | The relative directory path from the asset root to the directory containing the referenced asset. |
| Resource Name | The name of the referenced resource: the filename without its corresponding extension. |
| Extension | The extension corresponding to the asset file format. |

An asset's file path is constructed as follows.

```text
asset_root / subdirectory / (resource_name + extension)
```

For example, the following information:

- Asset Root: `assets`
- Subdirectory: `test_scene/geometries`
- Resource Name: `panel`
- Extension: `.tgeo`

produces the following file path.

```text
assets/test_scene/geometries/panel.tgeo
```

The asset root, subdirectory, and resource name are determined by the user. The asset root reference base must be consistent between asset generation and use.

## 5. Model Asset References

An Untextured Model (.umesh_model) references existing Untextured Mesh files (.umesh), which in turn reference geometry (.ugeo) and Phong material (.phong_mat) assets. Model mesh subdirectories are relative to the same asset root, not the model file's directory. A model defines the coordinate hierarchy and mesh bindings; debug visualization and runtime control are not stored in the asset.
