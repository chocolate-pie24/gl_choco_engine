// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_TEXTURED_GEOMETRY_RESOURCE_MANAGER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_TEXTURED_GEOMETRY_RESOURCE_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct textured_geometry_resource_manager textured_geometry_resource_manager_t;

typedef struct renderer_backend_context renderer_backend_context_t;
typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct textured_vertex textured_vertex_t;
typedef struct draw_range draw_range_t;
typedef struct gpu_buffer_manager_status gpu_buffer_manager_status_t;
typedef struct aabb_3d aabb_3d_t;

typedef struct textured_geometry_resource_manager_config {
    size_t max_geometry_count;      /**< 最大登録Geometry数 */
    size_t vertex_capacity;         /**< VBOに登録可能な最大頂点数 */
    size_t index_capacity;          /**< EBOに登録可能な最大インデックス数 */
    size_t max_allocation_count;    /**< 最大同時GPU Allocation数 */
} textured_geometry_resource_manager_config_t;

resource_pipeline_result_t textured_geometry_resource_manager_create(const textured_geometry_resource_manager_config_t* config_, renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, textured_geometry_resource_manager_t** out_resource_manager_);
resource_pipeline_result_t textured_geometry_resource_manager_deinitialize(textured_geometry_resource_manager_t* resource_manager_);
resource_pipeline_result_t textured_geometry_resource_manager_resource_import(textured_geometry_resource_manager_t* resource_manager_, const char* resource_name_, const textured_vertex_t* vertices_, size_t vertex_count_, const uint32_t* indices_, size_t index_count_, bool create_aabb_, uint16_t* out_geometry_id_);
resource_pipeline_result_t textured_geometry_resource_manager_resource_acquire(textured_geometry_resource_manager_t* resource_manager_, const char* resource_name_, uint16_t* out_geometry_id_);
resource_pipeline_result_t textured_geometry_resource_manager_resource_release(textured_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_);
resource_pipeline_result_t textured_geometry_resource_manager_resource_exists(const textured_geometry_resource_manager_t* resource_manager_, const char* resource_name_, bool* out_exists_);
resource_pipeline_result_t textured_geometry_resource_manager_resource_exists_by_id(const textured_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, bool* out_exists_);
resource_pipeline_result_t textured_geometry_resource_manager_draw_range_get(textured_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, draw_range_t* out_vertex_range_, draw_range_t* out_index_range_);
resource_pipeline_result_t textured_geometry_resource_manager_local_aabb_get(textured_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, aabb_3d_t* out_aabb_3d_);
resource_pipeline_result_t textured_geometry_resource_manager_resource_name_get(textured_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, const char** out_resource_name_);
resource_pipeline_result_t textured_geometry_resource_manager_vbo_bind(textured_geometry_resource_manager_t* resource_manager_);
resource_pipeline_result_t textured_geometry_resource_manager_ebo_bind(textured_geometry_resource_manager_t* resource_manager_);
resource_pipeline_result_t textured_geometry_resource_manager_vbo_unbind(textured_geometry_resource_manager_t* resource_manager_);
resource_pipeline_result_t textured_geometry_resource_manager_ebo_unbind(textured_geometry_resource_manager_t* resource_manager_);
void textured_geometry_resource_manager_vbo_status_get(const textured_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_);
void textured_geometry_resource_manager_ebo_status_get(const textured_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_);
bool textured_geometry_resource_manager_is_valid(const textured_geometry_resource_manager_t* resource_manager_);

#ifdef __cplusplus
}
#endif
#endif
