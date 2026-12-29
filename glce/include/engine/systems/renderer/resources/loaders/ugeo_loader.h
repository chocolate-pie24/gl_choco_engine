// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_UGEO_LOADER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_UGEO_LOADER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"

loader_result_t ugeo_loader_load(const char* fullpath_, size_t* out_vertex_count_, point_normal_vertex_t** out_vertices_);

void ugeo_loader_vertices_destroy(point_normal_vertex_t** vertices_);

#ifdef __cplusplus
}
#endif
#endif
