// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_TEXTURE_IMPORT_CONFIG_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_TEXTURE_IMPORT_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct texture_import_config texture_import_config_t;

resource_pipeline_result_t texture_import_config_create_for_file_import(const char* resource_name_, const char* asset_root_path_, const char* asset_sub_directory_, const char* asset_filename_, const char* asset_file_extension_, texture_import_config_t** out_config_);

resource_pipeline_result_t texture_import_config_create_for_solid_color_import(const char* resource_name_, uint8_t red_, uint8_t green_, uint8_t blue_, texture_import_config_t** out_config_);

resource_pipeline_result_t texture_import_config_create_for_builtin_import(uint16_t builtin_texture_id_, texture_import_config_t** out_config_);

void texture_import_config_destroy(texture_import_config_t** config_);

bool texture_import_config_is_valid(const texture_import_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
