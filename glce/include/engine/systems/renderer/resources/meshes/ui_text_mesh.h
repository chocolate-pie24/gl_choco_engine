// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_MESHES_UI_TEXT_MESH_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_MESHES_UI_TEXT_MESH_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "engine/base/choco_math/math_types.h"

#include "engine/systems/renderer/core/renderer_types.h"

typedef struct ui_text_mesh {
    draw_range_t range;
    uint16_t font_id;
    vec4u8_t color;
} ui_text_mesh_t;

#ifdef __cplusplus
}
#endif
#endif
