<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 chocolate-pie24 -->

# BMP Texture — Supported GLCE Subset

## 1. Overview

This specification defines the subset of BMP accepted by GLCE as texture assets. No GLCE-specific version field is added.

## 2. Supported Headers / Pixel Formats

| Item | Supported Range |
|---|---|
| Signature | BM (0x4D42) |
| File Header | 14 bytes, reserved fields = 0 |
| DIB Header | BITMAPINFOHEADER (40 bytes) |
| biPlanes | 1 |
| biCompression | BI_RGB (0, uncompressed) |
| biBitCount | 24 or 32 |
| biWidth | Positive int32 |
| biHeight | int32 other than 0 and INT32_MIN |
| bfOffBits | Greater than or equal to 54 and less than bfSize |
| bfSize | Greater than 54 and large enough to contain the pixel data |

Multibyte header fields are little-endian. The byte order is BGR for 24-bit pixels and BGRA for 32-bit pixels. Palette-based formats, 16-bit pixels, compressed formats, bitfields, and other DIB headers are not supported.

## 3. Row Layout / Orientation

The row size is `width × (bits_per_pixel / 8)` bytes rounded up to a 4-byte boundary. All pixel data, including padding, must be present in the file.

A positive height denotes bottom-up orientation, and a negative height denotes top-down orientation. In texture coordinates, the top-left corner of the image is (0, 0), and the bottom-right corner is (1, 1).

## 4. Texture Usage

The 4th byte of a 32-bit pixel is treated as alpha. If alpha is not required, 24-bit pixels can be used.
