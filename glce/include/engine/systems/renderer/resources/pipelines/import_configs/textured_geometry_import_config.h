// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_TEXTURED_GEOMETRY_IMPORT_CONFIG_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_TEXTURED_GEOMETRY_IMPORT_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct textured_geometry_import_config textured_geometry_import_config_t;

typedef struct textured_vertex textured_vertex_t;

resource_pipeline_result_t textured_geometry_import_config_create_for_vertex_import(const char* resource_name_, const textured_vertex_t* vertices_, size_t vertex_count_, const uint32_t* indices_, size_t index_count_, bool create_aabb_, textured_geometry_import_config_t** out_config_);

void textured_geometry_import_config_destroy(textured_geometry_import_config_t** config_);

bool textured_geometry_import_config_is_valid(const textured_geometry_import_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
