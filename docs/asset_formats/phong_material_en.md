<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Phong Material File Format (.phong_mat)

Version: 1

## 1. Overview

This format stores Phong reflection coefficients. Texture map references are stored in the mesh descriptor. See the [README](README_en.md) for the common syntax.

## 2. Fields

| Key | Required | Type / Range | Default if omitted |
|---|---|---|---|
| version | Yes | 1 | None |
| diffuse | Yes | Each RGB component is finite, from 0 to 1 | None |
| ambient | No | Each RGB component is finite, from 0 to 1 | diffuse × 0.1 |
| specular | No | Each RGB component is finite, from 0 to 1 | [0, 0, 0] |
| shininess | No | Finite float, greater than or equal to 0 | 32 |

RGB values use the `[r, g, b]` form. Square brackets and commas are required. Each numeric value follows the representation accepted by C's `%f` conversion. NaN, infinity, and extraneous characters following numeric values are not allowed. Keys and values must each contain 1 to 31 characters.

An explicitly specified zero is a valid value and is not overwritten by the default for an omitted field. No fixed upper limit is imposed on shininess beyond the representable range of float.

## 3. Example

```ini
version = 1
diffuse = [0.8, 0.7, 0.6]
ambient = [0.08, 0.07, 0.06]
specular = [0.2, 0.2, 0.2]
shininess = 32
```
