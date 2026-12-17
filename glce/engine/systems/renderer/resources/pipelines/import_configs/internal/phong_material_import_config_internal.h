// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_INTERNAL_PHONG_MATERIAL_IMPORT_CONFIG_INTERNAL_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_INTERNAL_PHONG_MATERIAL_IMPORT_CONFIG_INTERNAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "engine/systems/renderer/resources/materials/material_types.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct choco_string choco_string_t;

typedef struct phong_material_import_config {
    resource_import_source_t source_type;

    choco_string_t* resource_name;

    union {
        struct {
            choco_string_t* file_fullpath;
        } file;

        struct {
            phong_material_t material;
        } material;
    } source;
} phong_material_import_config_t;

#ifdef __cplusplus
}
#endif
#endif
