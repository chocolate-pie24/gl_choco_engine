// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_UNTEXTURED_MESH_RESOURCE_OPERATION_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_UNTEXTURED_MESH_RESOURCE_OPERATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/meshes/untextured_mesh.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

typedef struct renderer_frontend renderer_frontend_t;

typedef struct point_normal_geometry_import_config point_normal_geometry_import_config_t;
typedef struct phong_material_import_config phong_material_import_config_t;
typedef struct aabb_3d aabb_3d_t;
typedef struct line_mesh line_mesh_t;

renderer_frontend_result_t renderer_frontend_untextured_mesh_import(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, bool create_aabb_, untextured_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_import_or_acquire(renderer_frontend_t* renderer_frontend_, const point_normal_geometry_import_config_t* geometry_config_, const phong_material_import_config_t* material_config_, untextured_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* geometry_resource_name_, const char* material_resource_name_, untextured_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_release(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_, aabb_3d_t* out_aabb_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_aabb_mesh_create(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* src_mesh_, vec4u8_t color_, line_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_axis_mesh_create(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* src_mesh_, untextured_mesh_t out_mesh_[3]);

#ifdef __cplusplus
}
#endif
#endif
