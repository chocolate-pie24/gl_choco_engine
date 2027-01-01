<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# GLCE Asset File Formats

最終更新: 2027-01-02

## 1. 目的と対象

本ディレクトリはGLCEが受理するAsset File Formatの外部仕様を定義する。GLCEの内部実装を知らなくてもAsset生成Toolを開発できることを目標とする。

| Format | 拡張子 | 表現 | ドキュメントリンク |
|---|---|---|---|
| Untextured Geometry | `.ugeo` | Binary | [仕様](untextured_geometry_ja.md) |
| Textured Geometry | `.tgeo` | Binary | [仕様](textured_geometry_ja.md) |
| UI Geometry | `.ui_geom` | ASCII | [仕様](ui_geometry_ja.md) |
| Phong Material | `.phong_mat` | ASCII | [仕様](phong_material_ja.md) |
| Untextured Mesh | `.umesh` | ASCII | [仕様](untextured_mesh_ja.md) |
| Textured Mesh | `.tmesh` | ASCII | [仕様](textured_mesh_ja.md) |
| Untextured Model | `.umesh_model` | ASCII（Section形式） | [仕様](untextured_model_ja.md) |
| BMP | `.bmp` | Binary | [対応範囲](bmp_ja.md) |

GLCE向けのAssetを生成するための変換Toolを提供している。

- [OBJ Converter](../../tools/obj_converter/README.md)
- [STL Converter](../../tools/stl_converter/README.md)

## 2. 共通Binary表現

- 1 Byte = 8 bit。多Byte整数と浮動小数点値はLittle Endian。
- `uint16` は2 Byteの符号なし整数、`uint32` は4 Byteの符号なし整数、`uint8` は1 Byteの符号なし整数、`int8` は1 Byteの2の補数符号付き整数、`float32` はIEEE 754 binary32。
- OffsetはByte単位で0始まり。暗黙のPadding、C ABI依存のStruct Layout、Pointer、GPU IDを格納しない。
- Native Binary Geometryの先頭は `uint16 version` とし、Version 1を使用する。Magic Numberは持たない。拡張子でFormatを識別する。
- Native Binary Geometry（.tgeo / .ugeo）のHeaderは64 Byte固定とし、File Offset 64からDataを格納する。Headerには将来の拡張用のReserved領域を設ける。Asset生成ToolはReserved領域の全Byteを0で埋める。Reserved領域に新しいFieldを割り当てる際はFormat Versionを更新する。
- 未対応Version、切り詰め、余剰Data、CountとData Sizeの不整合は受理しない。実行環境の容量上限はFile Format上の表現範囲とは別である。

BMPについては個別仕様に従う。

## 3. ASCII Key / Value共通構文

Version 1のGLCE独自ASCII Format（UI Geometry / Phong Material / Mesh / Model）のKey / Valueに適用する。前者3種はFlatなKey / Value形式、Modelは明示的な開始・終了Markerを持つSection形式とする。

- Key / Valueのlogical lineにつき `key = value` を1つ記述する。空行と、先頭のSpace / Tabを除いて `#` から始まる行を無視する。
- `=` は1行に1つ。Key / Value周囲のSpace / Tabは許容する。Key内部の空白、Value内部のTab、Inline Commentは不可。Value内部のSpaceの可否は各Fieldに従う。
- KeyはCase-sensitive。各Scope（Flat File / Top-level / 個々のSection）内で順序は任意。未知Key、同一Scope内の重複Key、必須Key欠落、空Valueを拒否する。
- `version = 1` を必須とする。未対応Versionは受理しない。
- GLCEが受理するKey / Valueの長さの上限は実装上の制限であり、File Formatの仕様とは別である。

Model FileはTop-levelのVersionとCoordinate / Mesh Bindingの各Sectionを持つ。Section Marker、座標階層、Transform、必須 / 任意Fieldは[Untextured Model仕様](untextured_model_ja.md)に従う。本ディレクトリではTextured Model File Formatはまだ定義しない。

## 4. Asset配置と参照

ApplicationがAsset Rootを決定する。Scene固有AssetはScene単位で配置し、他Sceneを参照しない。同一内容を別Sceneで利用する場合はコピーする。Shader等のEngine用AssetはScene単位の配置規約の対象外とする。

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

Assetの参照には以下の情報を使用する。

| 項目 | 定義 |
|---|---|
| Asset Root | Assetの参照基準となるDirectory。Applicationが決定する。 |
| Subdirectory | Asset Rootを基準とした、対象Assetが配置されている相対Directory Path。 |
| Resource Name | 対象Resourceの名前。ファイル名から対応する拡張子を除いた文字列。 |
| Extension | Asset File Formatに対応する拡張子。 |

AssetのFile Pathは以下のように構成される。

```text
asset_root / subdirectory / (resource_name + extension)
```

例えば、以下の情報から、

- Asset Root: `assets`
- Subdirectory: `test_scene/geometries`
- Resource Name: `panel`
- Extension: `.tgeo`

以下のFile Pathが得られる。

```text
assets/test_scene/geometries/panel.tgeo
```

Asset Root、SubdirectoryおよびResource Nameはユーザーが決定する。Asset Rootの基準はAssetの生成時と利用時で一致させる。

## 5. Model Asset参照

Untextured Model (.umesh_model)は既存のUntextured Mesh (.umesh)を参照し、MeshはGeometry (.ugeo)およびPhong Material (.phong_mat)を参照する。Modelが参照するMesh SubdirectoryはModel File配置Directoryではなく、共通のAsset Rootを基準とする。Modelは座標階層とMesh Bindingを定義する。Debug表示とRuntime制御はAssetに格納しない。
