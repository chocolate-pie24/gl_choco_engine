// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_MODEL_3D_TRANSFORM_TREE_MODEL_3D_TRANSFORM_TREE_H
#define GLCE_ENGINE_MODEL_3D_TRANSFORM_TREE_MODEL_3D_TRANSFORM_TREE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "engine/base/linmath.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/model_3d/core/model_3d_types.h"

typedef struct model_3d_transform_tree model_3d_transform_tree_t;

model_3d_result_t model_3d_transform_tree_create(size_t coordinate_count_, const model_3d_coordinate_t* coordinates_, model_3d_transform_tree_t** out_tree_);

void model_3d_transform_tree_destroy(model_3d_transform_tree_t** tree_);

model_3d_result_t model_3d_transform_tree_clone(const model_3d_transform_tree_t* src_, model_3d_transform_tree_t** out_tree_);

model_3d_result_t model_3d_transform_tree_translate_set(model_3d_transform_tree_t* tree_, uint16_t coordinate_id_, vec3f_t translate_);

model_3d_result_t model_3d_transform_tree_rotation_set(model_3d_transform_tree_t* tree_, uint16_t coordinate_id_, vec3f_t rotation_);

model_3d_result_t model_3d_transform_tree_world_matrix_get(const model_3d_transform_tree_t* tree_, uint16_t coordinate_id_, mat4x4f_t* out_matrix_);

bool model_3d_transform_tree_is_valid(const model_3d_transform_tree_t* tree_);

#ifdef __cplusplus
}
#endif
#endif
