// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_POINT_NORMAL_GEOMETRY_IMPORT_CONFIG_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_POINT_NORMAL_GEOMETRY_IMPORT_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct point_normal_geometry_import_config point_normal_geometry_import_config_t;

typedef struct point_normal_vertex point_normal_vertex_t;

resource_pipeline_result_t point_normal_geometry_import_config_create_for_file_import(const char* resource_name_, const char* asset_root_path_, const char* asset_sub_directory_, const char* asset_filename_, const char* asset_file_extension_, bool create_aabb_, point_normal_geometry_import_config_t** out_config_);

resource_pipeline_result_t point_normal_geometry_import_config_create_for_vertex_import(const char* resource_name_, const point_normal_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, point_normal_geometry_import_config_t** out_config_);

void point_normal_geometry_import_config_destroy(point_normal_geometry_import_config_t** config_);

bool point_normal_geometry_import_config_is_valid(const point_normal_geometry_import_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
