<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# GLCE Untextured Model File Format

最終更新: 2027-01-02

## 1. 目的と対象

Untextured Model Fileは座標系の階層と、既存Untextured Mesh Assetの座標系へのBindingを定義する。初期Local TransformとModelの構成を記述するものであり、GeometryやMaterialのData自体は格納しない。

| 項目 | 仕様 |
|---|---|
| 拡張子 | `.umesh_model` |
| 表現 | ASCII、Section形式のKey / Value Text |
| Format Version | 1 |
| 参照するMesh Format | [Untextured Mesh (.umesh)](untextured_mesh_ja.md) |

複数Mesh、同一Mesh Assetへの複数参照、Meshを持たないCoordinateを定義できる。Vertex Data、Phong Material定義、Texture、Animation、制御Logic、Debug表示設定は格納しない。

本仕様はUntextured Model専用であり、Untextured / Texturedの混在ModelやTextured Model File Formatを定義しない。

## 2. File構造と構文

[GLCE Asset File Formats](README_ja.md) のASCII Key / Value共通構文に従い、以下のModel固有の規則を適用する。

- Top-levelにDecimal整数値 `1` の `version` を一度だけ記述する。可読性のためSectionより前に記述する。Section内部には記述しない。
- 1個以上の `[coordinate]` Sectionと1個以上の `[mesh]` Sectionを持つ。
- Sectionの開始 / 終了MarkerはCase-sensitiveとし、`[coordinate]`、`[/coordinate]`、`[mesh]`、`[/mesh]` をそれぞれ前後の空白なしで1行に記述する。
- Sectionの入れ子は不可。開始Markerに対応する終了Markerで閉じる。
- 各Section内のKeyの順序は任意。許容される各Keyを高々1回記述する。未知Key、重複Key、必須Key欠落、空Valueは不正とする。
- Coordinate SectionとMesh Sectionの記述順序は混在してよい。Coordinate IDの昇順記述は要求しない。各Sectionの件数からCountを決定し、明示的なCount Fieldを格納しない。
- 空行と `#` から始まる行全体のCommentを許容する。Inline Commentおよび引用符・Escapeによる文字列表現は定義しない。生成時はASCII Text、LF改行を使用する。

## 3. Coordinate Section

```ini
[coordinate]
name = shoulder_pitch
id = 2
parent = 1
translate = [0.0, 0.0, 140.0]
rotation = [0.0, 0.0, 0.0]
[/coordinate]
```

| Key | 必須 | 型 | 意味 |
|---|---|---|---|
| `id` | Yes | uint16、10進数、1〜65535 | Coordinate ID |
| `parent` | Yes | uint16、10進数、0〜65535 | Parent Coordinate ID |
| `translate` | Yes | 有限なfloat32値3個 | Parentを基準としたLocal Translation [X, Y, Z] |
| `rotation` | Yes | 有限なfloat32値3個 | Local Euler Rotation [X, Y, Z]、単位はdegree |
| `name` | Yes | 空でない文字列 | Applicationが利用するCoordinate Name |

Vectorは角括弧内に数値3個をカンマ区切りで記述する。小数点にピリオドを用いた10進表記を推奨し、Vectorの各成分には指数表記も利用できる。NaN、Infinityは不正とする。Translationと参照する全Geometryの長さ単位を一致させる。File Formatは単位を格納せず、単位変換も行わない。

明示的に定義されるすべてのCoordinateは空でないCoordinate Nameを持つ。NameはApplication固有の意味付け・識別に用い、Topologyの構築には使用しない。汎用Model FormatはName全体の一意性を要求しない。Applicationは自身の用途に応じて追加のName要件を設けることができる。暗黙Root（ID 0）はFileで定義しないため、File上のNameを持たない。

### Coordinate階層

Coordinate Section数をNとする。

- IDは1〜Nの連続した値とし、各IDは一度だけ出現する。Nはuint16の表現範囲内とする。
- ID 0はGLCEが初期Identity Transformで暗黙生成するRootであり、Coordinate Sectionで定義しない。
- Parentは0またはFileで定義されたIDでなければならない。
- 全CoordinateはParentを辿ることで暗黙Rootに到達する。自己参照や循環を許容しない。
- 複数のCoordinateが同一Parentを参照してよい。
- Mesh Bindingを持たないCoordinateを許容する。

### Transform規約

Column Vectorを用いたLocal Matrixは以下のとおり。

```text
R_local = Rx(rotation.x) * Ry(rotation.y) * Rz(rotation.z)
M_local = T(translate) * R_local
M_world = M_parent_world * M_local
```

Fileでの角度単位はdegree。Column Vectorに対して右側のRotationから適用される。World Matrixには暗黙RootのRuntime Transformも含まれる。Model APIによって後からRootや各Local Translation / Rotationを更新できる。Fileは初期値のみを定義する。

Version 1にScale Fieldは存在しない。

## 4. Mesh Binding Section

```ini
[mesh]
name = motor
mesh_subdirectory = sample_robot_scene/meshes
coordinate_id = 1
[/mesh]
```

| Key | 必須 | 型 | 意味 |
|---|---|---|---|
| `name` | Yes | 空でない文字列 | 参照する `.umesh` のResource Name（拡張子なし） |
| `mesh_subdirectory` | Yes | 空でない文字列 | Applicationが決定するAsset Rootを基準としたMeshの相対Directory |
| `coordinate_id` | Yes | uint16、10進数、1〜65535 | File内で定義されたCoordinate ID |

`name` はMesh AssetのResource Nameであり、Bindingに別途割り当てる識別名ではない。Coordinate IDは明示定義されたCoordinateを参照する。暗黙Root ID 0へのMesh Bindingは許容しない。

同一Coordinateを複数Mesh Sectionから参照できる。また、同一Mesh Assetを複数Mesh Sectionから参照できる。各Sectionが独立したBindingであり、参照したCoordinateのWorld Matrixで描画される。同じGeometry / Material Fileを複製せず、同一Assetを異なる位置・姿勢で利用できる。

## 5. Asset参照

ApplicationがAsset Root、Model Subdirectory、Model Resource Nameを指定する。GLCEはそれらに `.umesh_model` の拡張子を加えてModelのPathを構築する。

例:

```text
asset_root:             assets
model_subdirectory:     sample_robot_scene/models
model_resource_name:    robot_sample

assets/sample_robot_scene/models/robot_sample.umesh_model
```

§4のMesh Bindingによって参照するFileは以下となる。

```text
assets/sample_robot_scene/meshes/motor.umesh
```

Mesh SubdirectoryはModel Fileの配置DirectoryではなくAsset Rootを基準とする。参照先の `.umesh` がGeometry / Material Assetを指定する。その他のNative Formatと同じAsset配置・参照規約に従う。

## 6. 記述例

同一Motor Meshを異なるCoordinateで2回使用し、Meshを持たないTCPを定義する小規模な構文例である。Sample Robot Asset全体の定義ではない。

```ini
version = 1

[coordinate]
name = base
id = 1
parent = 0
translate = [0.0, 0.0, 0.0]
rotation = [0.0, 0.0, 0.0]
[/coordinate]

[coordinate]
name = joint
id = 2
parent = 1
translate = [0.0, 0.0, 140.0]
rotation = [-90.0, 0.0, 0.0]
[/coordinate]

[coordinate]
name = tcp
id = 3
parent = 2
translate = [50.0, 0.0, 0.0]
rotation = [0.0, 0.0, 0.0]
[/coordinate]

[mesh]
name = motor
mesh_subdirectory = sample_robot_scene/meshes
coordinate_id = 1
[/mesh]

[mesh]
name = motor
mesh_subdirectory = sample_robot_scene/meshes
coordinate_id = 2
[/mesh]
```

暗黙Root、Coordinate 1、Coordinate 2、Coordinate 3は親子階層を形成する。Meshを持つのはCoordinate 1、2のみである。

## 7. 妥当性と実装上の制限

Asset生成ToolはVersion 1、正しいSection構文、有限なTransform値、上記規則を満たすCoordinate階層、および既存Coordinateと参照可能なMesh Assetを指定したBindingを生成する。参照先AssetはそれぞれのFormat仕様に従う。

IDの表現範囲やFile構文はFormatの制約である。文字列長、行長、Allocation容量、Renderer Resource容量等のRuntime上限は別の実装上の制限である。File Formatを満たしていても、実行環境の容量不足によりLoadできない場合がある。

Debug AABB / Debug Axisの生成・表示、Model配置・動作、Application固有のCoordinateの意味、Resource LifetimeはRuntimeの責務であり、FileのFieldとして定義しない。
