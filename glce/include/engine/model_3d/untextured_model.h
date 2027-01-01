// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_MODEL_3D_UNTEXTURED_MODEL_H
#define GLCE_ENGINE_MODEL_3D_UNTEXTURED_MODEL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "engine/base/linmath.h"
#include "engine/model_3d/core/model_3d_types.h"

typedef struct untextured_model untextured_model_t;

typedef struct render_packet render_packet_t;
typedef struct renderer_frontend renderer_frontend_t;
typedef struct choco_string choco_string_t;

typedef struct {
    uint16_t coordinate_id;
    choco_string_t* coordinate_name;
} coordinate_description_t;

typedef struct {
    uint16_t coordinate_id;
    choco_string_t* resource_name;
} mesh_description_t;

typedef struct {
    size_t mesh_count;
    mesh_description_t* mesh_descriptions;

    size_t coordinate_count;
    coordinate_description_t* coordinate_descriptions;
} model_description_t;

model_3d_result_t untextured_model_create(
    renderer_frontend_t* renderer_frontend_,
    const char* asset_root_path_,
    const char* model_subdirectory_,
    const char* model_resource_name_,
    bool create_debug_aabb_,
    vec4u8_t debug_aabb_color_,
    untextured_model_t** out_model_,
    model_description_t** out_description_);

model_3d_result_t untextured_model_destroy(renderer_frontend_t* renderer_frontend_, untextured_model_t** model_);

void model_description_destroy(model_description_t** description_);

model_3d_result_t untextured_model_render_packet_push(const untextured_model_t* model_, bool show_debug_aabb_, render_packet_t* packet_);

model_3d_result_t untextured_model_draw_request_count_get(const untextured_model_t* model_, bool show_debug_aabb_, untextured_model_draw_request_count_t* out_request_count_);

model_3d_result_t untextured_model_translate_set(untextured_model_t* model_, uint16_t coordinate_id_, vec3f_t translate_);

model_3d_result_t untextured_model_rotation_set(untextured_model_t* model_, uint16_t coordinate_id_, vec3f_t rotation_);

model_3d_result_t untextured_model_world_matrix_get(const untextured_model_t* model_, uint16_t coordinate_id_, mat4x4f_t* out_matrix_);

bool untextured_model_is_valid(const untextured_model_t* model_);

bool model_description_is_valid(const model_description_t* descriptor_);

#ifdef __cplusplus
}
#endif
#endif
