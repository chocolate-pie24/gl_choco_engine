<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# Phong Material File Format (.phong_mat)

Version: 1

## 1. 概要

Phong反射係数を格納する。Texture Map参照はMesh Descriptorが保持する。共通構文は [README](README_ja.md) を参照する。

## 2. Field

| Key | 必須 | 型・範囲 | 省略時 |
|---|---|---|---|
| version | Yes | 1 | なし |
| diffuse | Yes | RGB各成分 finite、0〜1 | なし |
| ambient | No | RGB各成分 finite、0〜1 | diffuse × 0.1 |
| specular | No | RGB各成分 finite、0〜1 | [0, 0, 0] |
| shininess | No | finite float、0以上 | 32 |

RGBは `[r, g, b]` 形式。角括弧とCommaは必須。各数値の表現はCの `%f` 変換に従う。NaN / Infinityおよび数値の後の余分な文字は不可。Key / Valueは各1〜31文字。

明示的なゼロは有効値であり、省略時の値で上書きしない。Shininessにはfloatの表現範囲以外の固定上限を設けない。

## 3. Example

```ini
version = 1
diffuse = [0.8, 0.7, 0.6]
ambient = [0.08, 0.07, 0.06]
specular = [0.2, 0.2, 0.2]
shininess = 32
```
