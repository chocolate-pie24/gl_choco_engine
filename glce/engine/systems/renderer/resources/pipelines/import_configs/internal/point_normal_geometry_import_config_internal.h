// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_INTERNAL_POINT_NORMAL_GEOMETRY_IMPORT_CONFIG_INTERNAL_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_IMPORT_CONFIGS_INTERNAL_POINT_NORMAL_GEOMETRY_IMPORT_CONFIG_INTERNAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct point_normal_vertex point_normal_vertex_t;
typedef struct choco_string choco_string_t;

typedef struct point_normal_geometry_import_config {
    resource_import_source_t source_type;

    choco_string_t* resource_name;
    bool create_aabb;

    union {
        struct {
            choco_string_t* file_fullpath;
        } file;

        struct {
            const point_normal_vertex_t* vertices;
            size_t vertex_count;
        } vertices;
    } source;
} point_normal_geometry_import_config_t;

#ifdef __cplusplus
}
#endif
#endif
