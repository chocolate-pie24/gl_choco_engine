// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_SHADERS_TEXTURED_MESH_SHADER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_SHADERS_TEXTURED_MESH_SHADER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "engine/base/linmath.h"

#include "engine/systems/renderer/resources/shaders/core/shader_resource_types.h"

typedef struct textured_mesh_shader textured_mesh_shader_t;

typedef struct renderer_backend_context renderer_backend_context_t; /**< Renderer Backend Contextのopaque型 */
typedef struct phong_material phong_material_t;

shader_result_t textured_mesh_shader_create(const char* vertex_shader_fullpath_, const char* fragment_shader_fullpath_, renderer_backend_context_t* backend_context_, textured_mesh_shader_t** out_shader_);

void textured_mesh_shader_destroy(renderer_backend_context_t* backend_context_, textured_mesh_shader_t** shader_);

shader_result_t textured_mesh_shader_use(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_);

shader_result_t textured_mesh_shader_model_matrix_set(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_, const mat4x4f_t* model_matrix_, bool should_transpose_);

shader_result_t textured_mesh_shader_view_matrix_set(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_, const mat4x4f_t* view_matrix_, bool should_transpose_);

shader_result_t textured_mesh_shader_projection_matrix_set(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_, const mat4x4f_t* projection_matrix_, bool should_transpose_);

shader_result_t textured_mesh_shader_directional_light_direction_set(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_, vec3f_t direction_);

shader_result_t textured_mesh_shader_directional_light_color_intensity_set(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_, vec3f_t color_, float intensity_);

shader_result_t textured_mesh_shader_ambient_light_color_intensity_set(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_, vec3f_t color_, float intensity_);

shader_result_t textured_mesh_shader_material_set(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_, const phong_material_t* material_);

bool textured_mesh_shader_is_valid(const renderer_backend_context_t* backend_context_, const textured_mesh_shader_t* shader_);

#ifdef __cplusplus
}
#endif
#endif
