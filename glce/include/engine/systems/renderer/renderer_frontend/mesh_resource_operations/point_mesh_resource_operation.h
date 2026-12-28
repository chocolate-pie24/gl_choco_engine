// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_POINT_MESH_RESOURCE_OPERATION_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_POINT_MESH_RESOURCE_OPERATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

typedef struct renderer_frontend renderer_frontend_t;

typedef struct static_point_geometry_import_config static_point_geometry_import_config_t;
typedef struct point_vertex point_vertex_t;
typedef struct static_point_mesh static_point_mesh_t;
typedef struct dynamic_point_mesh dynamic_point_mesh_t;
typedef struct aabb_3d aabb_3d_t;
typedef struct line_mesh line_mesh_t;

// for Static Point Mesh.
renderer_frontend_result_t renderer_frontend_static_point_mesh_import_or_acquire(renderer_frontend_t* renderer_frontend_, const static_point_geometry_import_config_t* geometry_config_, static_point_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_static_point_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* resource_name_, static_point_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_static_point_mesh_release(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_);

renderer_frontend_result_t renderer_frontend_static_point_mesh_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_, aabb_3d_t* out_aabb_);

renderer_frontend_result_t renderer_frontend_static_point_mesh_aabb_mesh_create(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* src_mesh_, vec4u8_t color_, line_mesh_t* out_mesh_);

// for Dynamic Point Mesh.
renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_create_from_vertices(renderer_frontend_t* renderer_frontend_, const point_vertex_t* vertices_, size_t vertex_count_, dynamic_point_mesh_t* out_mesh_, aabb_3d_t* out_local_aabb_);

#ifdef __cplusplus
}
#endif
#endif
