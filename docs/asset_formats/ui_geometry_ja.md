<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# UI Geometry File Format (.ui_geom)

Version: 1

## 1. 概要

UI上の矩形Geometryの幅と高さを格納するASCII Format。共通構文は [README](README_ja.md) を参照する。

## 2. Field

| Key | 必須 | 型・範囲 | 内容 |
|---|---|---|---|
| version | Yes | 1 | Format Version |
| icon_width | Yes | 1〜2147483647の整数 | 矩形の幅 |
| icon_height | Yes | 1〜2147483647の整数 | 矩形の高さ |

icon_widthおよびicon_heightはASCII digit（0〜9）のみで構成する10進整数とし、1〜10文字で記述する。符号は不可。Leading Zeroは許容する。

## 3. Example

```ini
version = 1
icon_width = 64
icon_height = 32
```

幅64、高さ32の矩形Geometryを表す。Textureの参照は本Formatに含めない。
