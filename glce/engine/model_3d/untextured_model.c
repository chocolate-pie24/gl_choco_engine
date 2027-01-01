// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/model_3d/untextured_model.h"

#include "engine/model_3d/transform_tree/model_3d_transform_tree.h"
#include "engine/model_3d/mesh_map/untextured_model_mesh_map.h"

struct untextured_model {
    model_3d_transform_tree_t* transform_tree;
    untextured_model_mesh_map_t* mesh_map;
};
