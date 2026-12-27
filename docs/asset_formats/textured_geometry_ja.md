<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Textured Geometry File Format (.tgeo)

Version: 1

## 1. 概要

位置、法線、UV、Tangentを持つIndexed Triangle Listを格納する。共通Binary表現は [README](README_ja.md) を参照する。

## 2. Header (64 Byte)

| Offset | 型 | Field | 内容 |
|---:|---|---|---|
| 0 | uint16 | version | 1 |
| 2 | uint32 | vertex_count | 正の頂点数 |
| 6 | uint32 | index_count | Index数。正の3の倍数 |
| 10 | uint8 × 54 | reserved | 将来の拡張用。生成時は全Byteを0とする |

## 3. Vertex Layout (28 Byte / Vertex)

| Vertex内Offset | 型 | Field | 内容 |
|---:|---|---|---|
| 0 | float32 × 3 | position | x, y, z |
| 12 | int8 × 3 | normal | nx, ny, nz |
| 15 | int8 | normal padding | 0 |
| 16 | float32 × 2 | tex_coord | u, v |
| 24 | int8 × 3 | tangent | tx, ty, tz |
| 27 | int8 | tangent handedness | +127 または -127 |

Vertex ArrayはFile Offset 64から連続して格納する。

position、normal、tangentはModel Local座標系で表現する。座標系は右手系とし、Triangleの正面から見たVertexの並び順は反時計回りとする。

normalおよびtangentのXYZ各成分はSigned Normalized表現とし、-127〜127の整数で格納する。-127が-1、127が+1を表す。

tex_coordは正規化Texture座標とする。画像左上が (0, 0)、右下が (1, 1) であり、uは右方向、vは下方向に増加する。

tangent handednessは+127が+1、-127が-1を表す。Bitangentは次式で表す。

`B = cross(N, T) × handedness`

ここでN、T、BはそれぞれNormal、Tangent、Bitangentを表す。1 Triangleを構成する3 VertexのHandednessは同じ符号とする。必要に応じてVertexを分離する。

## 4. Index Array

開始Offsetは `64 + 28 × vertex_count`。

各Indexはuint32、Geometry-local、0始まり。すべて `index < vertex_count` を満たす。3 Indexずつ1 Triangleを構成する。

## 5. File Size

File Size（Byte）は正確に `64 + 28 × vertex_count + 4 × index_count` とする。末尾の余剰Dataは許容しない。
