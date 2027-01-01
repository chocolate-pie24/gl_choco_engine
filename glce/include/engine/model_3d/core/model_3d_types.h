// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_MODEL_3D_CORE_MODEL_3D_TYPES_H
#define GLCE_ENGINE_MODEL_3D_CORE_MODEL_3D_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "engine/core/geometry_primitive/vertex.h"

typedef enum {
    MODEL_3D_TYPE_UNTEXTURED,
    MODEL_3D_TYPE_TEXTURED,
} model_3d_type_t;

typedef enum {
    MODEL_3D_SUCCESS = 0,
    MODEL_3D_INVALID_ARGUMENT,
    MODEL_3D_RUNTIME_ERROR,
    MODEL_3D_NO_MEMORY,
    MODEL_3D_LIMIT_EXCEEDED,
    MODEL_3D_BAD_OPERATION,
    MODEL_3D_DATA_CORRUPTED,
    MODEL_3D_OVERFLOW,
    MODEL_3D_UNSUPPORTED_FILE,
    MODEL_3D_UNDEFINED_ERROR,
} model_3d_result_t;

typedef struct {
    uint16_t coordinate_id;
    uint16_t parent_coordinate_id;

    vec3f_t translate;
    vec3f_t rotation;
} model_3d_coordinate_t;

typedef struct {
    size_t untextured_mesh_count;
    size_t line_mesh_count;
} untextured_model_draw_request_count_t;

bool model_3d_type_is_valid(model_3d_type_t type_);

bool model_3d_coordinate_is_valid(model_3d_coordinate_t coordinate_);

#ifdef __cplusplus
}
#endif
#endif
