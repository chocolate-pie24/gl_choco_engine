// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_MODEL_3D_UNTEXTURED_MODEL_UNTEXTURED_MODEL_MESH_MAP_H
#define GLCE_ENGINE_MODEL_3D_UNTEXTURED_MODEL_UNTEXTURED_MODEL_MESH_MAP_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#include "engine/model_3d/core/model_3d_types.h"
#include "engine/model_3d/loader/model_3d_config_loader.h"

typedef struct untextured_model_mesh_map untextured_model_mesh_map_t;

typedef struct renderer_frontend renderer_frontend_t;
typedef struct render_packet render_packet_t;
typedef struct model_3d_transform_tree model_3d_transform_tree_t;

typedef struct {
    size_t untextured_mesh_count;
    size_t line_mesh_count;
} untextured_model_draw_request_count_t;

model_3d_result_t untextured_model_mesh_map_create(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, const model_3d_config_t* config_, bool create_debug_aabb_, vec4u8_t debug_aabb_color_, bool create_debug_axis_, untextured_model_mesh_map_t** out_mesh_map_);

model_3d_result_t untextured_model_mesh_map_destroy(renderer_frontend_t* renderer_frontend_, untextured_model_mesh_map_t** mesh_map_);

model_3d_result_t untextured_model_mesh_map_render_packet_push(const untextured_model_mesh_map_t* mesh_map_, const model_3d_transform_tree_t* tree_, bool show_debug_aabb_, bool show_debug_axis_, render_packet_t* packet_);

model_3d_result_t untextured_model_mesh_map_draw_request_count_get(const untextured_model_mesh_map_t* mesh_map_, untextured_model_draw_request_count_t* out_count_);

#ifdef __cplusplus
}
#endif
#endif
