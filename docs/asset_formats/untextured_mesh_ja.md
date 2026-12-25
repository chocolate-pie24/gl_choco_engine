<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Untextured Mesh File Format (.umesh)

Version: 1

## 1. 概要

1 Untextured Meshを構成するGeometryとMaterialの参照を格納するASCII Format。共通構文およびAsset参照方法は [README](README_ja.md) を参照する。

## 2. Field

| Key | 必須 | 内容 |
|---|---|---|
| version | Yes | 1 |
| geometry_subdirectory | Yes | GeometryのSubdirectory |
| geometry_resource_name | Yes | GeometryのResource Name（[.ugeo](untextured_geometry_ja.md)） |
| material_subdirectory | Yes | MaterialのSubdirectory |
| material_resource_name | Yes | MaterialのResource Name（[.phong_mat](phong_material_ja.md)） |

## 3. Example

Asset Rootを `assets` とした場合。

```ini
version = 1
geometry_subdirectory = test_scene/geometries
geometry_resource_name = panel
material_subdirectory = test_scene/materials
material_resource_name = panel
```

- Geometry: `assets/test_scene/geometries/panel.ugeo`
- Material: `assets/test_scene/materials/panel.phong_mat`
