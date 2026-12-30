// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "application/scenes/scene_concretes/demos/brokenstoneslab/brokenstoneslab.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>  // TODO: remove this.
#include <math.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/choco_math.h"
#include "engine/base/linmath.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/camera/flight_camera.h"

#include "engine/light/directional_light.h"
#include "engine/light/ambient_light.h"

#include "engine/systems/platform_system/core/platform_system_types.h"

#include "engine/systems/renderer/resources/materials/material_types.h"
#include "engine/systems/renderer/resources/meshes/textured_mesh.h"
#include "engine/systems/renderer/resources/meshes/line_mesh.h"

#include "engine/systems/renderer/render_packet/render_packet.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/textured_mesh_resource_operation.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/line_mesh_resource_operation.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/untextured_mesh_resource_operation.h"

#include "engine/systems/renderer/renderer_frontend/mesh_renderers/textured_mesh_renderer.h"
#include "engine/systems/renderer/renderer_frontend/mesh_renderers/line_mesh_renderer.h"
#include "engine/systems/renderer/renderer_frontend/mesh_renderers/untextured_mesh_renderer.h"
#include "engine/systems/renderer/renderer_frontend/renderer_frontend.h"

#include "application/scenes/core/scene_types.h"
#include "application/scenes/core/scene_err_utils.h"

typedef struct {
    float delta_time;

    // Textured Mesh.
    textured_mesh_t mesh;
    line_mesh_t debug_aabb_mesh;
    untextured_mesh_t debug_axis_meshes[3];
    mat4x4f_t model_matrix;
    float mesh_rotation_angle;

    // Lighting.
    directional_light_t directional_light;
    ambient_light_t ambient_light;

    // Camera.
    flight_camera_t* flight_camera;
    float camera_speed;
    mat4x4f_t view_matrix;
    mat4x4f_t projection_matrix;

    // Rendering.
    render_packet_t* render_packet;
} brokenstoneslab_t;

static const float s_default_fovy_degrees = 45.0f;
static const float s_default_near_clip = 0.1f;
static const float s_default_far_clip = 3000.0f;

// Vtable Functions.
static scene_result_t brokenstoneslab_create(renderer_frontend_t* renderer_frontend_, const void* scene_config_, const char* asset_root_path_, int framebuffer_width_, int framebuffer_height_, void** out_scene_concrete_);
static void brokenstoneslab_destroy(renderer_frontend_t* renderer_frontend_, void** scene_concrete_);
static scene_result_t brokenstoneslab_update(void* scene_concrete_, const platform_event_view_t* event_view_, float delta_time_, bool window_resized_, int framebuffer_width_, int framebuffer_height_);
static scene_result_t brokenstoneslab_draw(void* scene_concrete_, renderer_frontend_t* renderer_frontend_);
static bool brokenstoneslab_is_valid(const void* scene_concrete_);

// Camera.
static scene_result_t brokenstoneslab_camera_create(const flight_camera_key_bind_t* camera_key_binds_, int framebuffer_width_, int framebuffer_height_, mat4x4f_t* out_view_matrix_, mat4x4f_t* out_projection_matrix_, flight_camera_t** out_flight_camera_);

// Render Packet.
static scene_result_t render_packet_build(const brokenstoneslab_t* brokenstoneslab_, render_packet_t* packet_);

static const scene_vtable_t s_brokenstoneslab_vtable = {
    .scene_create = brokenstoneslab_create,
    .scene_destroy = brokenstoneslab_destroy,
    .scene_draw = brokenstoneslab_draw,
    .scene_update = brokenstoneslab_update,
    .scene_is_valid = brokenstoneslab_is_valid,
};

const scene_vtable_t* brokenstoneslab_vtable_get(void) {
    return &s_brokenstoneslab_vtable;
}

static scene_result_t brokenstoneslab_create(renderer_frontend_t* renderer_frontend_, const void* scene_config_, const char* asset_root_path_, int framebuffer_width_, int framebuffer_height_, void** out_scene_concrete_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    render_packet_result_t ret_render_packet = RENDER_PACKET_INVALID_ARGUMENT;
    light_result_t ret_light = LIGHT_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    const brokenstoneslab_config_t* scene_config = NULL;
    brokenstoneslab_t* tmp_brokenstoneslab = NULL;
    flight_camera_t* tmp_flight_camera = NULL;
    render_packet_t* tmp_render_packet = NULL;

    bool textured_mesh_imported = false;
    bool aabb_mesh_imported = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(scene_config_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_scene_concrete_, ret, SCENE_BAD_OPERATION);
    if(0 >= framebuffer_width_ || 0 >= framebuffer_height_) {
        ret = SCENE_INVALID_ARGUMENT;
        ERROR_MESSAGE("brokenstoneslab_create(%s) - Provided framebuffer_width_ or framebuffer_height_ is not valid.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(brokenstoneslab_t), GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION, (void**)&tmp_brokenstoneslab);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = scene_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("brokenstoneslab_create(%s) - general_allocator_allocate failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_create(16 * MIB, &tmp_render_packet);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("brokenstoneslab_create(%s) - render_packet_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Camera.
    scene_config = (const brokenstoneslab_config_t*)scene_config_;
    ret = brokenstoneslab_camera_create(scene_config->flight_camera_keybinds, framebuffer_width_, framebuffer_height_, &tmp_brokenstoneslab->view_matrix, &tmp_brokenstoneslab->projection_matrix, &tmp_flight_camera);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("brokenstoneslab_create(%s) - brokenstoneslab_camera_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Lighting.
    // NOTE: 設定値の意味
    // direction: 正面から少し斜め上の光で、面の違いが見やすい
    // color: 白色光。色による影響を除外できる
    // intensity: 明るさの計算と結果を比較しやすい
    ret_light = directional_light_initialize(vec3f_initialize(0.4f, 0.8f, 1.0f), vec3f_initialize(1.0f, 1.0f, 1.0f), 1.0f, &tmp_brokenstoneslab->directional_light);
    if(LIGHT_SUCCESS != ret_light) {
        ret = scene_result_convert_light(ret_light);
        ERROR_MESSAGE("brokenstoneslab_create(%s) - directional_light_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_light = ambient_light_initialize(vec3f_initialize(1.0f, 1.0f, 1.0f), 1.0f, &tmp_brokenstoneslab->ambient_light);
    if(LIGHT_SUCCESS != ret_light) {
        ret = scene_result_convert_light(ret_light);
        ERROR_MESSAGE("brokenstoneslab_create(%s) - ambient_light_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // BrokenStoneSlab Mesh.
    ret_renderer_frontend = renderer_frontend_textured_mesh_import(renderer_frontend_, asset_root_path_, "brokenstoneslab_scene/meshes", "stone", true, &tmp_brokenstoneslab->mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("brokenstoneslab_create(%s) - renderer_frontend_textured_mesh_import failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    textured_mesh_imported = true;
    ret_renderer_frontend = renderer_frontend_textured_mesh_aabb_mesh_create(renderer_frontend_, &tmp_brokenstoneslab->mesh, vec4u8_initialize(255, 0, 0, 255), &tmp_brokenstoneslab->debug_aabb_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("brokenstoneslab_create(%s) - renderer_frontend_textured_mesh_aabb_mesh_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    aabb_mesh_imported = true;
    ret_renderer_frontend = renderer_frontend_textured_mesh_axis_mesh_create(renderer_frontend_, &tmp_brokenstoneslab->mesh, tmp_brokenstoneslab->debug_axis_meshes);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("brokenstoneslab_create(%s) - renderer_frontend_textured_mesh_axis_mesh_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    tmp_brokenstoneslab->flight_camera = tmp_flight_camera;
    tmp_brokenstoneslab->camera_speed = 10.0f;
    tmp_brokenstoneslab->render_packet = tmp_render_packet;

    tmp_brokenstoneslab->delta_time = 0.0f;

    mat4f_identity(&tmp_brokenstoneslab->model_matrix);
    mat4f_translation(vec3f_initialize(0.0f, 0.0f, -3.0f), &tmp_brokenstoneslab->model_matrix);
    tmp_brokenstoneslab->mesh_rotation_angle = 0.0f;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!brokenstoneslab_is_valid(tmp_brokenstoneslab)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("brokenstoneslab_create(%s) - Result validation failed for 'tmp_brokenstoneslab'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_scene_concrete_ = (void*)tmp_brokenstoneslab;
    scene_config = NULL;
    tmp_brokenstoneslab = NULL;
    tmp_flight_camera = NULL;
    tmp_render_packet = NULL;

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }
    if(aabb_mesh_imported) {
        ret_renderer_frontend = renderer_frontend_line_mesh_release(renderer_frontend_, &tmp_brokenstoneslab->debug_aabb_mesh);
        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
            ERROR_MESSAGE("brokenstoneslab_create(%s) - Debug AABB mesh rollback failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(textured_mesh_imported) {
        ret_renderer_frontend = renderer_frontend_textured_mesh_release(renderer_frontend_, &tmp_brokenstoneslab->mesh);
        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
            ERROR_MESSAGE("brokenstoneslab_create(%s) - Textured mesh rollback failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_render_packet) {
        render_packet_destroy(&tmp_render_packet);
    }
    if(NULL != tmp_flight_camera) {
        flight_camera_destroy(&tmp_flight_camera);
    }
    if(NULL != tmp_brokenstoneslab) {
        general_allocator_free((void**)&tmp_brokenstoneslab, GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION);
    }
    return ret;
}

static void brokenstoneslab_destroy(renderer_frontend_t* renderer_frontend_, void** scene_concrete_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    if(NULL == scene_concrete_ || NULL == *scene_concrete_ || NULL == renderer_frontend_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!brokenstoneslab_is_valid(*scene_concrete_)) {
        ERROR_MESSAGE("brokenstoneslab_destroy(%s) - Precondition validation failed for 'scene_concrete_'.", scene_result_to_str(SCENE_DATA_CORRUPTED));
        return;
    }
#endif

    brokenstoneslab_t* brokenstoneslab = (brokenstoneslab_t*)(*scene_concrete_);

    ret_renderer_frontend = renderer_frontend_textured_mesh_release(renderer_frontend_, &brokenstoneslab->mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("brokenstoneslab_destroy(%s) - renderer_frontend_textured_mesh_release failed.", scene_result_to_str(ret));
        return;
    }
    ret_renderer_frontend = renderer_frontend_line_mesh_release(renderer_frontend_, &brokenstoneslab->debug_aabb_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("brokenstoneslab_destroy(%s) - renderer_frontend_line_mesh_release failed.", scene_result_to_str(ret));
        return;
    }
    for(size_t i = 0; i != 3; ++i) {
        ret_renderer_frontend = renderer_frontend_untextured_mesh_release(renderer_frontend_, &brokenstoneslab->debug_axis_meshes[i]);
        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
            ERROR_MESSAGE("brokenstoneslab_destroy(%s) - renderer_frontend_untextured_mesh_release failed.", scene_result_to_str(ret));
            if(SCENE_DATA_CORRUPTED == ret) {
                return;
            }
        }
    }

    render_packet_destroy(&brokenstoneslab->render_packet);
    flight_camera_destroy(&brokenstoneslab->flight_camera);

    general_allocator_free((void**)scene_concrete_, GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION);
}

static scene_result_t brokenstoneslab_update(void* scene_concrete_, const platform_event_view_t* event_view_, float delta_time_, bool window_resized_, int framebuffer_width_, int framebuffer_height_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    camera_result_t ret_camera = CAMERA_INVALID_ARGUMENT;

    brokenstoneslab_t* brokenstoneslab = NULL;

    float aspect = 0.0f;
    bool projection_changed = false;
    bool view_changed = false;

    IF_ARG_NULL_GOTO_CLEANUP(scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(event_view_, ret, SCENE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!brokenstoneslab_is_valid(scene_concrete_)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("brokenstoneslab_update(%s) - Precondition validation failed for 'scene_concrete_'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    brokenstoneslab = (brokenstoneslab_t*)scene_concrete_;

    for(size_t i = 0; i != event_view_->keyboard_event_count; ++i) {
        ret_camera = flight_camera_command_update(brokenstoneslab->flight_camera, &event_view_->keyboard_events[i]);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("brokenstoneslab_update(%s) - flight_camera_command_update failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    ret_camera = flight_camera_command_execute(brokenstoneslab->flight_camera, brokenstoneslab->camera_speed, delta_time_, &view_changed);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("brokenstoneslab_update(%s) - flight_camera_command_execute failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    if(window_resized_ && 0 < framebuffer_height_ && 0 < framebuffer_width_) { // window最小化等でframebuffer_heightが0の場合は視錐台の更新は行わない
        aspect = (float)framebuffer_width_ / (float)framebuffer_height_;
        ret_camera = flight_camera_viewing_frustum_update(brokenstoneslab->flight_camera, s_default_fovy_degrees, aspect, s_default_near_clip, s_default_far_clip);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("brokenstoneslab_update(%s) - flight_camera_viewing_frustum_update failed.", scene_result_to_str(ret));
            goto cleanup;
        }
        projection_changed = true;
    }

    if(view_changed) {
        ret_camera = flight_camera_view_matrix_get(brokenstoneslab->flight_camera, &brokenstoneslab->view_matrix);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("brokenstoneslab_update(%s) - flight_camera_view_matrix_get failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    if(projection_changed) {
        ret_camera = flight_camera_perspective_matrix_get(brokenstoneslab->flight_camera, &brokenstoneslab->projection_matrix);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("brokenstoneslab_update(%s) - flight_camera_perspective_matrix_get failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    brokenstoneslab->delta_time = delta_time_;

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

static scene_result_t brokenstoneslab_draw(void* scene_concrete_, renderer_frontend_t* renderer_frontend_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    brokenstoneslab_t* brokenstoneslab = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!brokenstoneslab_is_valid(scene_concrete_)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("brokenstoneslab_draw(%s) - Precondition validation failed for 'scene_concrete_'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    brokenstoneslab = (brokenstoneslab_t*)scene_concrete_;

    ret = render_packet_build(brokenstoneslab, brokenstoneslab->render_packet);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("brokenstoneslab_draw(%s) - render_packet_build failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_textured_mesh_render_update(renderer_frontend_, &brokenstoneslab->view_matrix, &brokenstoneslab->projection_matrix, &brokenstoneslab->directional_light, &brokenstoneslab->ambient_light);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("brokenstoneslab_draw(%s) - renderer_frontend_textured_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_line_mesh_render_update(renderer_frontend_, &brokenstoneslab->view_matrix, &brokenstoneslab->projection_matrix);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("brokenstoneslab_draw(%s) - renderer_frontend_line_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_untextured_mesh_render_update(renderer_frontend_, &brokenstoneslab->view_matrix, &brokenstoneslab->projection_matrix, &brokenstoneslab->directional_light, &brokenstoneslab->ambient_light);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("brokenstoneslab_draw(%s) - renderer_frontend_untextured_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_draw_packet(brokenstoneslab->render_packet, renderer_frontend_);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("brokenstoneslab_draw(%s) - renderer_frontend_draw_packet failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

static bool brokenstoneslab_is_valid(const void* scene_concrete_) {
    if(NULL == scene_concrete_) {
        return false;
    }
    return true;
}

static scene_result_t brokenstoneslab_camera_create(const flight_camera_key_bind_t* camera_key_binds_, int framebuffer_width_, int framebuffer_height_, mat4x4f_t* out_view_matrix_, mat4x4f_t* out_projection_matrix_, flight_camera_t** out_flight_camera_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    camera_result_t ret_camera = CAMERA_INVALID_ARGUMENT;

    flight_camera_t* tmp_flight_camera = NULL;

    float aspect = 0.0f;
    mat4x4f_t tmp_view_matrix = { 0 };
    mat4x4f_t tmp_projection_matrix = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(camera_key_binds_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_view_matrix_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_projection_matrix_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_flight_camera_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_flight_camera_, ret, SCENE_BAD_OPERATION);
    if(framebuffer_width_ <= 0 || framebuffer_height_ <= 0) {
        ret = SCENE_INVALID_ARGUMENT;
        ERROR_MESSAGE("brokenstoneslab_camera_create(%s) - Provided framebuffer_width_ or framebuffer_height_ is not valid.", scene_result_to_str(ret));
        goto cleanup;
    }

    aspect = (float)framebuffer_width_ / (float)framebuffer_height_;
    ret_camera = flight_camera_create(camera_key_binds_, s_default_fovy_degrees, aspect, s_default_near_clip, s_default_far_clip, &tmp_flight_camera);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("brokenstoneslab_camera_create(%s) - flight_camera_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_camera = flight_camera_view_matrix_get(tmp_flight_camera, &tmp_view_matrix);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("brokenstoneslab_camera_create(%s) - flight_camera_view_matrix_get failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_camera = flight_camera_perspective_matrix_get(tmp_flight_camera, &tmp_projection_matrix);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("brokenstoneslab_camera_create(%s) - flight_camera_perspective_matrix_get failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    *out_flight_camera_ = tmp_flight_camera;
    *out_projection_matrix_ = tmp_projection_matrix;
    *out_view_matrix_ = tmp_view_matrix;
    tmp_flight_camera = NULL;

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_flight_camera) {
        flight_camera_destroy(&tmp_flight_camera);
    }
    return ret;
}

static scene_result_t render_packet_build(const brokenstoneslab_t* brokenstoneslab_, render_packet_t* packet_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    render_packet_result_t ret_render_packet = RENDER_PACKET_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(brokenstoneslab_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(packet_, ret, SCENE_INVALID_ARGUMENT);

    render_packet_deinitialize(packet_);
    ret_render_packet = render_packet_initialize(1, 0, 0, 3, 1, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_textured_mesh_push(&brokenstoneslab_->mesh, &brokenstoneslab_->model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_textured_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_line_mesh_push(&brokenstoneslab_->debug_aabb_mesh, &brokenstoneslab_->model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_line_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    for(size_t i = 0; i != 3; ++i) {
        ret_render_packet = render_packet_untextured_mesh_push(&brokenstoneslab_->debug_axis_meshes[i], &brokenstoneslab_->model_matrix, packet_);
        if(RENDER_PACKET_SUCCESS != ret_render_packet) {
            ret = scene_result_convert_render_packet(ret_render_packet);
            ERROR_MESSAGE("render_packet_build(%s) - render_packet_untextured_mesh_push failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}
