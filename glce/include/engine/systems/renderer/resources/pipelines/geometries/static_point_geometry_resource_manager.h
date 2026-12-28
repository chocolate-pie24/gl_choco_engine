// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_STATIC_POINT_GEOMETRY_RESOURCE_MANAGER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_STATIC_POINT_GEOMETRY_RESOURCE_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct static_point_geometry_resource_manager static_point_geometry_resource_manager_t;

typedef struct renderer_backend_context renderer_backend_context_t;
typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct point_vertex point_vertex_t;
typedef struct draw_range draw_range_t;
typedef struct aabb_3d aabb_3d_t;
typedef struct gpu_buffer_manager_status gpu_buffer_manager_status_t;

typedef struct static_point_geometry_resource_manager_config {
    size_t max_geometry_count;      /**< 最大登録Geometry数 */
    size_t static_point_capacity;   /**< VBOに格納可能な総点数 */
    size_t max_allocation_count;    /**< 最大同時GPU Allocation数 */
} static_point_geometry_resource_manager_config_t;

resource_pipeline_result_t static_point_geometry_resource_manager_create(const static_point_geometry_resource_manager_config_t* config_, renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, static_point_geometry_resource_manager_t** out_resource_manager_);

resource_pipeline_result_t static_point_geometry_resource_manager_deinitialize(static_point_geometry_resource_manager_t* resource_manager_);

resource_pipeline_result_t static_point_geometry_resource_manager_resource_import(static_point_geometry_resource_manager_t* resource_manager_, const char* resource_name_, const point_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, uint16_t* out_geometry_id_);

resource_pipeline_result_t static_point_geometry_resource_manager_resource_acquire(static_point_geometry_resource_manager_t* resource_manager_, const char* resource_name_, uint16_t* out_geometry_id_);

resource_pipeline_result_t static_point_geometry_resource_manager_resource_release(static_point_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_);

resource_pipeline_result_t static_point_geometry_resource_manager_resource_exists(static_point_geometry_resource_manager_t* resource_manager_, const char* resource_name_, bool* out_exists_);

resource_pipeline_result_t static_point_geometry_resource_manager_draw_range_get(static_point_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, draw_range_t* out_draw_range_);

resource_pipeline_result_t static_point_geometry_resource_manager_local_aabb_get(static_point_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, aabb_3d_t* out_aabb_3d_);

resource_pipeline_result_t static_point_geometry_resource_manager_resource_name_get(static_point_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, const char** out_resource_name_);

resource_pipeline_result_t static_point_geometry_resource_manager_vbo_bind(static_point_geometry_resource_manager_t* resource_manager_);

resource_pipeline_result_t static_point_geometry_resource_manager_vbo_unbind(static_point_geometry_resource_manager_t* resource_manager_);

void static_point_geometry_resource_manager_vbo_status_get(const static_point_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_);

bool static_point_geometry_resource_manager_is_valid(const static_point_geometry_resource_manager_t* resource_manager_);

#ifdef __cplusplus
}
#endif
#endif
