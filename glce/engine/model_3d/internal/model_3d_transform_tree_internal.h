// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_MODEL_3D_INTERNAL_MODEL_3D_TRANSFORM_TREE_INTERNAL_H
#define GLCE_ENGINE_MODEL_3D_INTERNAL_MODEL_3D_TRANSFORM_TREE_INTERNAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#include "engine/model_3d/core/model_3d_types.h"

struct model_3d_transform_tree {
    size_t coordinate_count;
    model_3d_coordinate_t* coordinates;
};

#ifdef __cplusplus
}
#endif
#endif
