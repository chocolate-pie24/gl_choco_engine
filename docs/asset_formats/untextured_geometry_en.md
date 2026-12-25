<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Untextured Geometry File Format (.ugeo)

Version: 1

## 1. Overview

This format stores a non-indexed triangle list with positions and normals. See the [README](README_en.md) for the common binary representation.

## 2. Header (6 Byte)

| Offset | Type | Field | Description |
|---:|---|---|---|
| 0 | uint16 | version | 1 |
| 2 | uint32 | vertex_count | Number of vertices; a positive multiple of 3 |

## 3. Vertex Layout (16 Byte / Vertex)

| Offset within vertex | Type | Field | Description |
|---:|---|---|---|
| 0 | float32 × 3 | position | x, y, z |
| 12 | int8 × 3 | normal | nx, ny, nz |
| 15 | int8 | padding | 0 |

The vertex array is stored contiguously starting at file offset 6. Every 3 vertices form one triangle.

position and normal are expressed in model-local coordinates. The coordinate system is right-handed, and vertices are ordered counterclockwise when viewed from the front of the triangle.

Each normal component uses a signed normalized representation and is stored as an integer in the range -127 to 127. A value of -127 represents -1, and 127 represents +1.
