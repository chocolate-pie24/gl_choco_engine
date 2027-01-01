// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_MODEL_3D_LOADER_MODEL_3D_CONFIG_LOADER_H
#define GLCE_ENGINE_MODEL_3D_LOADER_MODEL_3D_CONFIG_LOADER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

#include "engine/io_utils/glce_config_utility.h"

#include "engine/model_3d/core/model_3d_types.h"

typedef struct {
    uint16_t coordinate_id;

    char mesh_subdirectory[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char mesh_resource_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
} model_3d_mesh_binding_definition_t;

typedef struct {
    char coordinate_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
} model_3d_coordinate_name_t;

typedef struct {
    model_3d_type_t model_type;
    uint16_t config_file_version;

    size_t coordinate_count;
    model_3d_coordinate_t* coordinates;
    model_3d_coordinate_name_t* coordinate_names;

    size_t mesh_count;
    model_3d_mesh_binding_definition_t* mesh_bindings;
} model_3d_config_t;

model_3d_result_t model_3d_config_loader_load(const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, model_3d_type_t model_type_, model_3d_config_t** out_config_);

void model_3d_config_destroy(model_3d_config_t** config_);

bool model_3d_mesh_binding_definition_is_valid(const model_3d_mesh_binding_definition_t* difinition_);

bool model_3d_config_is_valid(const model_3d_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
