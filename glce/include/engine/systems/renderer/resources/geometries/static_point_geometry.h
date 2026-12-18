// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_GEOMETRIES_STATIC_POINT_GEOMETRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_GEOMETRIES_STATIC_POINT_GEOMETRY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"

typedef struct static_point_geometry static_point_geometry_t;   /**< static_point_geometryモジュール内部状態管理構造体 */

typedef struct gpu_buffer_manager gpu_buffer_manager_t;
typedef struct draw_range draw_range_t;
typedef struct point_vertex point_vertex_t;
typedef struct aabb_3d aabb_3d_t;

geometry_result_t static_point_geometry_create_from_vertices(gpu_buffer_manager_t* vbo_manager_, size_t vertex_count_, const point_vertex_t* vertices_, bool create_aabb_, static_point_geometry_t** out_geometry_);

geometry_result_t static_point_geometry_destroy(gpu_buffer_manager_t* vbo_manager_, static_point_geometry_t** geometry_);

geometry_result_t static_point_geometry_local_aabb_get(const static_point_geometry_t* geometry_, aabb_3d_t* out_aabb_);

geometry_result_t static_point_geometry_draw_range_get(const static_point_geometry_t* geometry_, draw_range_t* out_draw_range_);

bool static_point_geometry_is_valid(const static_point_geometry_t* geometry_);

#ifdef __cplusplus
}
#endif
#endif
