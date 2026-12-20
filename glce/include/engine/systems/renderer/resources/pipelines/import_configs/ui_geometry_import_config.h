// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_UI_GEOMETRY_IMPORT_CONFIG_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_UI_GEOMETRY_IMPORT_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct ui_geometry_import_config ui_geometry_import_config_t;

typedef struct ui_vertex ui_vertex_t;

resource_pipeline_result_t ui_geometry_import_config_create_for_file_import(const char* resource_name_, const char* asset_root_path_, const char* asset_sub_directory_, const char* asset_filename_, const char* asset_file_extension_, ui_geometry_import_config_t** out_config_);

resource_pipeline_result_t ui_geometry_import_config_create_for_vertex_import(const char* resource_name_, const ui_vertex_t* vertices_, size_t vertex_count_, const uint16_t* indices_, size_t index_count_, ui_geometry_import_config_t** out_config_);

void ui_geometry_import_config_destroy(ui_geometry_import_config_t** config_);

bool ui_geometry_import_config_is_valid(const ui_geometry_import_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
