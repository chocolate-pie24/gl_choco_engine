// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_TMESH_CONFIG_LOADER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_TMESH_CONFIG_LOADER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

#include "engine/io_utils/glce_config_utility.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"

typedef struct tmesh_config {
    uint16_t config_file_version;

    bool create_aabb;   // Debug用AABB生成フラグ
    bool create_axis;   // Debug用座標軸生成フラグ

    char geometry_subdirectory[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char geometry_resource_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char material_subdirectory[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char material_resource_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char diffuse_subdirectory[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char diffuse_resource_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char specular_subdirectory[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char specular_resource_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char normal_subdirectory[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
    char normal_resource_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE];
} tmesh_config_t;

loader_result_t tmesh_config_loader_load(const char* config_fullpath_, tmesh_config_t* out_config_);

bool tmesh_config_is_valid(const tmesh_config_t* config_);

#ifdef __cplusplus
}
#endif
#endif
