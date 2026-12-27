// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_TGEO_LOADER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_TGEO_LOADER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"

loader_result_t tgeo_loader_load(const char* fullpath_, size_t* out_vertex_count_, textured_vertex_t** out_vertices_, size_t* out_index_count_, uint32_t** out_indices_);

void tgeo_loader_vertices_indices_destroy(textured_vertex_t** vertices_, uint32_t** indices_);

#ifdef __cplusplus
}
#endif
#endif
