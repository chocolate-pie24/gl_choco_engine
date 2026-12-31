// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/meshes/line_mesh.h"
#include "engine/systems/renderer/resources/meshes/untextured_mesh.h"

typedef struct {
    uint16_t coordinate_id;

    untextured_mesh_t mesh;
    line_mesh_t debug_aabb_mesh;

    float debug_axis_length;
} untextured_model_mesh_binding_t;

struct untextured_model_mesh_map {
    size_t coordinate_count;

    size_t mesh_count;
    untextured_model_mesh_binding_t* mesh_bindings;

    bool debug_aabb_created;
    bool debug_axis_created;

    untextured_mesh_t debug_axis_meshes[3];
    float representative_axis_length;
};
