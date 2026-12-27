<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Untextured Geometry File Format (.ugeo)

Version: 1

## 1. 概要

位置と法線を持つNon-indexed Triangle Listを格納する。共通Binary表現は [README](README_ja.md) を参照する。

## 2. Header (64 Byte)

| Offset | 型 | Field | 内容 |
|---:|---|---|---|
| 0 | uint16 | version | 1 |
| 2 | uint32 | vertex_count | 頂点数。正の3の倍数 |
| 6 | uint8 × 58 | reserved | 将来の拡張用。生成時は全Byteを0とする |

## 3. Vertex Layout (16 Byte / Vertex)

| Vertex内Offset | 型 | Field | 内容 |
|---:|---|---|---|
| 0 | float32 × 3 | position | x, y, z |
| 12 | int8 × 3 | normal | nx, ny, nz |
| 15 | int8 | padding | 0 |

Vertex ArrayはFile Offset 64から連続して格納する。3 Vertexずつ1 Triangleを構成する。

positionとnormalはModel Local座標系で表現する。座標系は右手系とし、Triangleの正面から見たVertexの並び順は反時計回りとする。

normalの各成分はSigned Normalized表現とし、-127〜127の整数で格納する。-127が-1、127が+1を表す。

## 4. File Size

File Size（Byte）は正確に `64 + 16 × vertex_count` とする。末尾の余剰Dataは許容しない。
