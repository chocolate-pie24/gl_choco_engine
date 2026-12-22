// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_TEXTURES_BUILTIN_BUILTIN_TEXTURE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_TEXTURES_BUILTIN_BUILTIN_TEXTURE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

const uint8_t* builtin_texture_red_pixels_get(void);

const uint8_t* builtin_texture_green_pixels_get(void);

const uint8_t* builtin_texture_blue_pixels_get(void);

const uint8_t* builtin_texture_white_pixels_get(void);

const uint8_t* builtin_texture_flat_normal_pixels_get(void);

#ifdef __cplusplus
}
#endif
#endif
