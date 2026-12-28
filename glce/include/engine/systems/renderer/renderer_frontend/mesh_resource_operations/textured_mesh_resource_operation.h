// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_TEXTURED_MESH_RESOURCE_OPERATION_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_TEXTURED_MESH_RESOURCE_OPERATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

typedef struct renderer_frontend renderer_frontend_t;

typedef struct textured_geometry_import_config textured_geometry_import_config_t;
typedef struct phong_material_import_config phong_material_import_config_t;
typedef struct texture_import_config texture_import_config_t;
typedef struct textured_mesh textured_mesh_t;
typedef struct aabb_3d aabb_3d_t;
typedef struct line_mesh line_mesh_t;

renderer_frontend_result_t renderer_frontend_textured_mesh_import(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, bool create_aabb_, textured_mesh_t* out_mesh_);

// TODO: 廃止
renderer_frontend_result_t renderer_frontend_textured_mesh_import_or_acquire(renderer_frontend_t* renderer_frontend_, const textured_geometry_import_config_t* geometry_config_, const phong_material_import_config_t* material_config_, const texture_import_config_t* diffuse_texture_config_, const texture_import_config_t* specular_texture_config_, const texture_import_config_t* normal_texture_config_, textured_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_textured_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* geometry_resource_name_, const char* material_resource_name_, const char* diffuse_texture_resource_name_, const char* specular_texture_resource_name_, const char* normal_texture_resource_name_, textured_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_textured_mesh_release(renderer_frontend_t* renderer_frontend_, const textured_mesh_t* mesh_);

renderer_frontend_result_t renderer_frontend_textured_mesh_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const textured_mesh_t* mesh_, aabb_3d_t* out_aabb_);

renderer_frontend_result_t renderer_frontend_textured_mesh_aabb_mesh_create(renderer_frontend_t* renderer_frontend_, const textured_mesh_t* src_mesh_, vec4u8_t color_, line_mesh_t* out_mesh_);

#ifdef __cplusplus
}
#endif
#endif
