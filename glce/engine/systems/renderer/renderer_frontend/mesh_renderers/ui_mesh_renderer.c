// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_frontend/mesh_renderers/ui_mesh_renderer.h"

#include <stdbool.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_vao.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_frame_operations.h"

#include "engine/systems/renderer/resources/shaders/core/shader_resource_types.h"
#include "engine/systems/renderer/resources/shaders/ui_mesh_shader.h"

#include "engine/systems/renderer/resources/meshes/ui_mesh.h"

#include "engine/systems/renderer/resources/registries/texture/texture_registry.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/geometries/ui_geometry_resource_manager.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_err_utils.h"
#include "engine/systems/renderer/renderer_frontend/internal/renderer_frontend_internal.h"

renderer_frontend_result_t renderer_frontend_ui_mesh_draw(renderer_frontend_t* renderer_frontend_, const ui_mesh_t* mesh_, const mat4x4f_t* model_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;

    draw_range_t vertex_range = { 0 };
    draw_range_t index_range = { 0 };
    const texture_resource_t* texture_resource = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = ui_geometry_resource_manager_draw_range_get(renderer_frontend_->ui_geometry_resource_manager, mesh_->geometry_id, &vertex_range, &index_range);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - ui_geometry_resource_manager_draw_range_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - ui_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_mesh_shader_model_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader, model_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - ui_mesh_shader_model_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_bind(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    texture_resource = texture_registry_resource_get(renderer_frontend_->texture_registry, mesh_->texture_id);
    if(NULL == texture_resource) {
        // TODO: result codeを返す様に変更し、エラーコード変換を行う様に変更する
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - texture_registry_resource_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_texture = texture_resource_bind(texture_resource, TEXTURE_UNIT_DIFFUSE);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = renderer_frontend_result_convert_texture(ret_texture);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - texture_resource_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_draw_elements(renderer_frontend_->renderer_backend_context, RENDERING_PRIMITIVE_TRIANGLES, INDEX_TYPE_U16, &vertex_range, &index_range);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - renderer_backend_draw_elements failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(view_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(projection_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_shader = ui_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_render_update(%s) - ui_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_mesh_shader_projection_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader, projection_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_render_update(%s) - ui_mesh_shader_projection_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_mesh_shader_view_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader, view_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_render_update(%s) - ui_mesh_shader_view_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}
