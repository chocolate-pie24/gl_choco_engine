<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Untextured Mesh File Format (.umesh)

Version: 1

## 1. Overview

An ASCII format that stores references to the geometry and material comprising one untextured mesh. See the [README](README_en.md) for the common syntax and asset referencing method.

## 2. Fields

| Key | Required | Description |
|---|---|---|
| version | Yes | 1 |
| geometry_subdirectory | Yes | Geometry subdirectory |
| geometry_resource_name | Yes | Geometry resource name ([.ugeo](untextured_geometry_en.md)) |
| material_subdirectory | Yes | Material subdirectory |
| material_resource_name | Yes | Material resource name ([.phong_mat](phong_material_en.md)) |

## 3. Example

When the asset root is `assets`:

```ini
version = 1
geometry_subdirectory = test_scene/geometries
geometry_resource_name = panel
material_subdirectory = test_scene/materials
material_resource_name = panel
```

- Geometry: `assets/test_scene/geometries/panel.ugeo`
- Material: `assets/test_scene/materials/panel.phong_mat`
