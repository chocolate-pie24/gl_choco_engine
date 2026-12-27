<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Textured Geometry File Format (.tgeo)

Version: 1

## 1. Overview

This format stores an indexed triangle list with positions, normals, UV coordinates, and tangents. See the [README](README_en.md) for the common binary representation.

## 2. Header (64 Byte)

| Offset | Type | Field | Description |
|---:|---|---|---|
| 0 | uint16 | version | 1 |
| 2 | uint32 | vertex_count | Positive number of vertices |
| 6 | uint32 | index_count | Number of indices; a positive multiple of 3 |
| 10 | uint8 × 54 | reserved | Reserved for future extensions; all bytes must be zero when written |

## 3. Vertex Layout (28 Byte / Vertex)

| Offset within vertex | Type | Field | Description |
|---:|---|---|---|
| 0 | float32 × 3 | position | x, y, z |
| 12 | int8 × 3 | normal | nx, ny, nz |
| 15 | int8 | normal padding | 0 |
| 16 | float32 × 2 | tex_coord | u, v |
| 24 | int8 × 3 | tangent | tx, ty, tz |
| 27 | int8 | tangent handedness | +127 or -127 |

The vertex array is stored contiguously starting at file offset 64.

position, normal, and tangent are expressed in model-local coordinates. The coordinate system is right-handed, and vertices are ordered counterclockwise when viewed from the front of the triangle.

Each XYZ component of normal and tangent uses a signed normalized representation and is stored as an integer in the range -127 to 127. A value of -127 represents -1, and 127 represents +1.

tex_coord is expressed in normalized texture coordinates. The top-left corner of the image is (0, 0), and the bottom-right corner is (1, 1). u increases to the right, and v increases downward.

For tangent handedness, +127 represents +1, and -127 represents -1. The bitangent is expressed by the following equation.

`B = cross(N, T) × handedness`

Here, N, T, and B represent the normal, tangent, and bitangent, respectively. The 3 vertices forming a triangle must have the same handedness sign. Split vertices as necessary.

## 4. Index Array

The starting offset is `64 + 28 × vertex_count`.

Each index is a geometry-local, zero-based uint32. Every index must satisfy `index < vertex_count`. Every 3 indices form one triangle.

## 5. File Size

The file size in bytes must be exactly `64 + 28 × vertex_count + 4 × index_count`. No trailing data is allowed.
