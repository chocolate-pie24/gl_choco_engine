// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/textures/builtin/builtin_texture.h"

static const uint8_t s_red_pixels[3]         = {255,   0,   0};
static const uint8_t s_green_pixels[3]       = {  0, 255,   0};
static const uint8_t s_blue_pixels[3]        = {  0,   0, 255};
static const uint8_t s_white_pixels[3]       = {255, 255, 255};
static const uint8_t s_flat_normal_pixels[3] = {128, 128, 255};

const uint8_t* builtin_texture_red_pixels_get(void) {
    return s_red_pixels;
}

const uint8_t* builtin_texture_green_pixels_get(void) {
    return s_green_pixels;
}

const uint8_t* builtin_texture_blue_pixels_get(void) {
    return s_blue_pixels;
}

const uint8_t* builtin_texture_white_pixels_get(void) {
    return s_white_pixels;
}

const uint8_t* builtin_texture_flat_normal_pixels_get(void) {
    return s_flat_normal_pixels;
}
