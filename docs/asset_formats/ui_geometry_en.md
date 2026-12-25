<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# UI Geometry File Format (.ui_geom)

Version: 1

## 1. Overview

An ASCII format that stores the width and height of rectangular UI geometry. See the [README](README_en.md) for the common syntax.

## 2. Fields

| Key | Required | Type / Range | Description |
|---|---|---|---|
| version | Yes | 1 | Format version |
| icon_width | Yes | Integer from 1 to 2147483647 | Rectangle width |
| icon_height | Yes | Integer from 1 to 2147483647 | Rectangle height |

icon_width and icon_height are decimal integers composed only of ASCII digits (0–9), written using 1 to 10 characters. Signs are not allowed. Leading zeros are allowed.

## 3. Example

```ini
version = 1
icon_width = 64
icon_height = 32
```

This represents rectangular geometry with a width of 64 and a height of 32. Texture references are not included in this format.
