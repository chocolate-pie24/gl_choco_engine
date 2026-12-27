<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Untextured Geometry File Format (.ugeo)

Version: 1

## 1. Overview

This format stores a non-indexed triangle list with positions and normals. See the [README](README_en.md) for the common binary representation.

## 2. Header (64 Byte)

| Offset | Type | Field | Description |
|---:|---|---|---|
| 0 | uint16 | version | 1 |
| 2 | uint32 | vertex_count | Number of vertices; a positive multiple of 3 |
| 6 | uint8 × 58 | reserved | Reserved for future extensions; all bytes must be zero when written |

## 3. Vertex Layout (16 Byte / Vertex)

| Offset within vertex | Type | Field | Description |
|---:|---|---|---|
| 0 | float32 × 3 | position | x, y, z |
| 12 | int8 × 3 | normal | nx, ny, nz |
| 15 | int8 | padding | 0 |

The vertex array is stored contiguously starting at file offset 64. Every 3 vertices form one triangle.

position and normal are expressed in model-local coordinates. The coordinate system is right-handed, and vertices are ordered counterclockwise when viewed from the front of the triangle.

Each normal component uses a signed normalized representation and is stored as an integer in the range -127 to 127. A value of -127 represents -1, and 127 represents +1.

## 4. File Size

The file size in bytes must be exactly `64 + 16 × vertex_count`. No trailing data is allowed.
