<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Textured Mesh File Format (.tmesh)

Version: 1

## 1. 概要

1 Textured Meshを構成するGeometry、Material、Textureの参照を格納するASCII Format。共通構文およびAsset参照方法は [README](README_ja.md) を参照する。

## 2. Field

| Key | 必須 | 内容 |
|---|---|---|
| version | Yes | 1 |
| geometry_subdirectory | Yes | GeometryのSubdirectory |
| geometry_resource_name | Yes | GeometryのResource Name（[.tgeo](textured_geometry_ja.md)） |
| material_subdirectory | Yes | MaterialのSubdirectory |
| material_resource_name | Yes | MaterialのResource Name（[.phong_mat](phong_material_ja.md)） |
| diffuse_subdirectory | No | Diffuse MapのSubdirectory |
| diffuse_resource_name | No | Diffuse MapのResource Name（[.bmp](bmp_ja.md)） |
| specular_subdirectory | No | Specular MapのSubdirectory |
| specular_resource_name | No | Specular MapのResource Name（[.bmp](bmp_ja.md)） |
| normal_subdirectory | No | Normal MapのSubdirectory |
| normal_resource_name | No | Normal MapのResource Name（[.bmp](bmp_ja.md)） |

## 3. Texture Mapの省略

各MapのSubdirectoryとResource Nameは組として指定する。両方省略または両方指定とし、片方のみの指定は不可。

Texture Mapが省略された場合は、以下のDefault Textureを適用する。

| 省略Map | Default Texture |
|---|---|
| Diffuse | White (RGB 255, 255, 255) |
| Specular | White (RGB 255, 255, 255) |
| Normal | Flat Normal (RGB 128, 128, 255) |

明示参照されたFileが存在しない、または読み込みに失敗した場合は、Import失敗とし、Default TextureへのFallbackは行わない。

## 4. Example

Asset Rootを `assets` とした場合。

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
