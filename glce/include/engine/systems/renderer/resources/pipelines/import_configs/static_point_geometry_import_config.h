// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_STATIC_POINT_GEOMETRY_IMPORT_CONFIG_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_STATIC_POINT_GEOMETRY_IMPORT_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct static_point_geometry_import_config static_point_geometry_import_config_t;

typedef struct point_vertex point_vertex_t;

resource_pipeline_result_t static_point_geometry_import_config_create_for_vertex_import(const char* resource_name_, const point_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, static_point_geometry_import_config_t** out_config_);

void static_point_geometry_import_config_destroy(static_point_geometry_import_config_t** config_);

bool static_point_geometry_import_config_is_valid(const static_point_geometry_import_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
