// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_GEOMETRIES_STATIC_POINT_GEOMETRY_REGISTRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_GEOMETRIES_STATIC_POINT_GEOMETRY_REGISTRY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

typedef struct static_point_geometry_registry static_point_geometry_registry_t;   /**< 線分描画用ジオメトリレジストリのopaque型 */

typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct static_point_geometry static_point_geometry_t;                     /**< 点描画用ジオメトリのopaque型 */
typedef struct draw_range draw_range_t;
typedef struct gpu_buffer_manager gpu_buffer_manager_t;
typedef struct aabb_3d aabb_3d_t;

resource_registry_result_t static_point_geometry_registry_create(size_t max_geometry_count_, subsystem_allocator_t* allocator_, static_point_geometry_registry_t** out_registry_);

resource_registry_result_t static_point_geometry_registry_deinitialize(static_point_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_);

resource_registry_result_t static_point_geometry_registry_exists(const static_point_geometry_registry_t* registry_, const char* resource_name_, bool* out_exists_);

resource_registry_result_t static_point_geometry_registry_draw_range_get(const static_point_geometry_registry_t* registry_, uint16_t geometry_id_, draw_range_t* out_draw_range_);

resource_registry_result_t static_point_geometry_registry_local_aabb_get(const static_point_geometry_registry_t* registry_, uint16_t geometry_id_, aabb_3d_t* out_aabb_3d_);

resource_registry_result_t static_point_geometry_registry_resource_name_get(const static_point_geometry_registry_t* registry_, uint16_t geometry_id_, const char** out_resource_name_);

resource_registry_result_t static_point_geometry_registry_acquire(static_point_geometry_registry_t* registry_, const char* resource_name_, uint16_t* out_geometry_id_);

resource_registry_result_t static_point_geometry_registry_register(static_point_geometry_registry_t* registry_, const char* resource_name_, static_point_geometry_t** geometry_, uint16_t* out_geometry_id_);

resource_registry_result_t static_point_geometry_registry_release(static_point_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_, uint16_t geometry_id_);

bool static_point_geometry_registry_is_valid(const static_point_geometry_registry_t* registry_);

#ifdef __cplusplus
}
#endif
#endif
