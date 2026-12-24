// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RENDERERS_POINT_MESH_RENDERER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RENDERERS_POINT_MESH_RENDERER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

typedef struct renderer_frontend renderer_frontend_t;
typedef struct static_point_mesh static_point_mesh_t;
typedef struct dynamic_point_mesh dynamic_point_mesh_t;
typedef struct mat4x4f mat4x4f_t;

// Static / Dynamic 共用
renderer_frontend_result_t renderer_frontend_point_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_);

// for Static Point Mesh.
renderer_frontend_result_t renderer_frontend_static_point_mesh_draw(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

// for Dynamic Point Mesh.
renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_draw(renderer_frontend_t* renderer_frontend_, const dynamic_point_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_vbo_reset(renderer_frontend_t* renderer_frontend_);

#ifdef __cplusplus
}
#endif
#endif
