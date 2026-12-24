// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_PHONG_MATERIAL_IMPORT_CONFIG_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_PHONG_MATERIAL_IMPORT_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct phong_material_import_config phong_material_import_config_t;

typedef struct phong_material phong_material_t;

resource_pipeline_result_t phong_material_import_config_create_for_file_import(const char* resource_name_, const char* asset_root_path_, const char* asset_sub_directory_, const char* asset_filename_, const char* asset_file_extension_, phong_material_import_config_t** out_config_);

resource_pipeline_result_t phong_material_import_config_create_for_material_import(const char* resource_name_, const phong_material_t* material_, phong_material_import_config_t** out_config_);

void phong_material_import_config_destroy(phong_material_import_config_t** config_);

bool phong_material_import_config_is_valid(const phong_material_import_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
