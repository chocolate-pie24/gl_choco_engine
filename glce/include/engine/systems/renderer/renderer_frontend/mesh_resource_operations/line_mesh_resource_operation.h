// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_LINE_MESH_RESOURCE_OPERATION_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_LINE_MESH_RESOURCE_OPERATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

typedef struct renderer_frontend renderer_frontend_t;

typedef struct line_geometry_import_config line_geometry_import_config_t;
typedef struct line_mesh line_mesh_t;
typedef struct aabb_3d aabb_3d_t;

renderer_frontend_result_t renderer_frontend_line_mesh_import_or_acquire(renderer_frontend_t* renderer_frontend_, const line_geometry_import_config_t* geometry_config_, line_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_line_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* resource_name_, line_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_line_mesh_release(renderer_frontend_t* renderer_frontend_, const line_mesh_t* mesh_);

renderer_frontend_result_t renderer_frontend_line_mesh_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const line_mesh_t* mesh_, aabb_3d_t* out_aabb_);

#ifdef __cplusplus
}
#endif
#endif
