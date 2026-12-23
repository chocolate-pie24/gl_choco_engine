// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RENDERERS_TEXTURED_MESH_RENDERER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RENDERERS_TEXTURED_MESH_RENDERER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

typedef struct renderer_frontend renderer_frontend_t;
typedef struct textured_mesh textured_mesh_t;
typedef struct mat4x4f mat4x4f_t;
typedef struct directional_light directional_light_t;
typedef struct ambient_light ambient_light_t;

renderer_frontend_result_t renderer_frontend_textured_mesh_draw(renderer_frontend_t* renderer_frontend_, const textured_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

renderer_frontend_result_t renderer_frontend_textured_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_, const directional_light_t* directional_light_, const ambient_light_t* ambient_light_);

#ifdef __cplusplus
}
#endif
#endif
