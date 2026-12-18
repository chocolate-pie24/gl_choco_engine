// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_MESHES_DYNAMIC_POINT_MESH_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_MESHES_DYNAMIC_POINT_MESH_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "engine/systems/renderer/core/renderer_types.h"

typedef struct dynamic_point_mesh {
    draw_range_t range;
} dynamic_point_mesh_t;

#ifdef __cplusplus
}
#endif
#endif
