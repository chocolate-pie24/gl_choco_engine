<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# BMP Texture — GLCE対応範囲

## 1. 概要

GLCEがTexture Assetとして受理するBMPのSubsetを定義する。GLCE独自Versionは追加しない。

## 2. 対応Header / Pixel Format

| 項目 | 対応範囲 |
|---|---|
| Signature | BM (0x4D42) |
| File Header | 14 Byte、Reserved fields = 0 |
| DIB Header | BITMAPINFOHEADER (40 Byte) |
| biPlanes | 1 |
| biCompression | BI_RGB (0、非圧縮) |
| biBitCount | 24 または 32 |
| biWidth | 正のint32 |
| biHeight | 0およびINT32_MIN以外のint32 |
| bfOffBits | 54以上、bfSize未満 |
| bfSize | 54より大きく、Pixel Dataを包含する値 |

多Byte Header FieldはLittle Endian。24bitはBGR、32bitはBGRAのByte Orderとする。Palette形式、16bit、圧縮形式、Bitfields、他DIB Headerは対象外とする。

## 3. Row Layout / Orientation

Row Sizeは `width × (bits_per_pixel / 8)` Byteを4 Byte境界へ切り上げた値。Paddingを含む全Pixel DataがFile内に存在しなければならない。

正のHeightはBottom-up、負のHeightはTop-downを表す。Texture座標上の画像左上は (0, 0)、右下は (1, 1) とする。

## 4. Texture用途

32bitの第4 ByteはAlphaとして扱う。Alphaが不要な場合は24bitを使用できる。
