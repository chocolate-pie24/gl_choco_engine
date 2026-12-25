<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Textured Mesh File Format (.tmesh)

Version: 1

## 1. Overview

An ASCII format that stores references to the geometry, material, and textures comprising one textured mesh. See the [README](README_en.md) for the common syntax and asset referencing method.

## 2. Fields

| Key | Required | Description |
|---|---|---|
| version | Yes | 1 |
| geometry_subdirectory | Yes | Geometry subdirectory |
| geometry_resource_name | Yes | Geometry resource name ([.tgeo](textured_geometry_en.md)) |
| material_subdirectory | Yes | Material subdirectory |
| material_resource_name | Yes | Material resource name ([.phong_mat](phong_material_en.md)) |
| diffuse_subdirectory | No | Diffuse map subdirectory |
| diffuse_resource_name | No | Diffuse map resource name ([.bmp](bmp_en.md)) |
| specular_subdirectory | No | Specular map subdirectory |
| specular_resource_name | No | Specular map resource name ([.bmp](bmp_en.md)) |
| normal_subdirectory | No | Normal map subdirectory |
| normal_resource_name | No | Normal map resource name ([.bmp](bmp_en.md)) |

## 3. Omitted Texture Maps

The subdirectory and resource name of each map must be specified as a pair. Both fields must be omitted or both must be specified; specifying only one is not allowed.

When a texture map is omitted, the following default texture is applied.

| Omitted Map | Default Texture |
|---|---|
| Diffuse | White (RGB 255, 255, 255) |
| Specular | White (RGB 255, 255, 255) |
| Normal | Flat Normal (RGB 128, 128, 255) |

If an explicitly referenced file does not exist or fails to load, the import fails. No fallback to a default texture is performed.

## 4. Example

When the asset root is `assets`:

```ini
version = 1
geometry_subdirectory = test_scene/geometries
geometry_resource_name = panel
material_subdirectory = test_scene/materials
material_resource_name = panel
diffuse_subdirectory = test_scene/textures
diffuse_resource_name = panel_diffuse
```

- Geometry: `assets/test_scene/geometries/panel.tgeo`
- Material: `assets/test_scene/materials/panel.phong_mat`
- Diffuse Map: `assets/test_scene/textures/panel_diffuse.bmp`
- Specular Map: White
- Normal Map: Flat Normal
