// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_GEOMETRIES_TEXTURED_GEOMETRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_GEOMETRIES_TEXTURED_GEOMETRY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"

typedef struct textured_geometry textured_geometry_t;

typedef struct gpu_buffer_manager gpu_buffer_manager_t;
typedef struct aabb_3d aabb_3d_t;
typedef struct draw_range draw_range_t;

geometry_result_t textured_geometry_create_from_indexed_data(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, size_t vertex_count_, const textured_vertex_t* vertices_, size_t index_count_, const uint32_t* indices_, bool create_aabb_, textured_geometry_t** out_geometry_);

geometry_result_t textured_geometry_destroy(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, textured_geometry_t** geometry_);

geometry_result_t textured_geometry_local_aabb_get(const textured_geometry_t* geometry_, aabb_3d_t* out_aabb_);

geometry_result_t textured_geometry_draw_range_get(const textured_geometry_t* geometry_, draw_range_t* out_vbo_range_, draw_range_t* out_ebo_range_);

bool textured_geometry_is_valid(const textured_geometry_t* geometry_);

#ifdef __cplusplus
}
#endif
#endif
