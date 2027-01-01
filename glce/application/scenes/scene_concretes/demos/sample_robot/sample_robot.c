// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "application/scenes/scene_concretes/demos/sample_robot/sample_robot.h"

#include <stdbool.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"
#include "engine/base/linmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/containers/choco_string.h"

#include "engine/camera/core/camera_types.h"
#include "engine/camera/flight_camera.h"

#include "engine/light/core/light_types.h"
#include "engine/light/directional_light.h"
#include "engine/light/ambient_light.h"

#include "engine/systems/platform_system/core/platform_system_types.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/generators/line_grid_geometry.h"

#include "engine/systems/renderer/resources/meshes/line_mesh.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/line_geometry_import_config.h"

#include "engine/systems/renderer/render_packet/render_packet.h"

#include "engine/systems/renderer/renderer_frontend/renderer_frontend.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/line_mesh_resource_operation.h"
#include "engine/systems/renderer/renderer_frontend/mesh_renderers/line_mesh_renderer.h"
#include "engine/systems/renderer/renderer_frontend/mesh_renderers/untextured_mesh_renderer.h"

#include "engine/model_3d/untextured_model.h"

#include "application/scenes/core/scene_types.h"
#include "application/scenes/core/scene_err_utils.h"

typedef struct {
    uint16_t base_yaw;
    uint16_t shoulder_pitch;
    uint16_t elbow_pitch;
    uint16_t wrist_roll;
    uint16_t left_finger;
    uint16_t right_finger;
    uint16_t tcp;
} robot_coordinate_ids_t;

typedef struct {
    untextured_model_t* model;
    robot_coordinate_ids_t coordinate_ids;
} robot_instance_t;

typedef struct sample_robot {
    // Scene Config.
    sample_robot_scene_config_t scene_config;

    // Robot Models.
    robot_instance_t robot1;
    robot_instance_t robot2;
    float robot_animation_time;

    // Floor Grid.
    line_mesh_t floor_grid_mesh;
    mat4x4f_t floor_grid_model_matrix;

    // Camera.
    flight_camera_t* flight_camera;
    float camera_speed;
    mat4x4f_t view_matrix;
    mat4x4f_t projection_matrix;

    // Lighting.
    directional_light_t directional_light;
    ambient_light_t ambient_light;

    // Rendering.
    render_packet_t* render_packet;
} sample_robot_t;

static const float s_default_fovy_degrees = 45.0f;
static const float s_default_near_clip = 0.1f;
static const float s_default_far_clip = 3000.0f;

// Vtable Functions.
static scene_result_t sample_robot_create(renderer_frontend_t* renderer_frontend_, const void* scene_config_, const char* asset_root_path_, int framebuffer_width_, int framebuffer_height_, void** out_scene_concrete_);
static void sample_robot_destroy(renderer_frontend_t* renderer_frontend_, void** scene_concrete_);
static scene_result_t sample_robot_update(void* scene_concrete_, const platform_event_view_t* event_view_, float delta_time_, bool window_resized_, int framebuffer_width_, int framebuffer_height_);
static scene_result_t sample_robot_draw(void* scene_concrete_, renderer_frontend_t* renderer_frontend_);
static bool sample_robot_is_valid(const void* scene_concrete_);

// Robot.
static scene_result_t robot_animation_update(float delta_time_, sample_robot_t* sample_robot_);
static scene_result_t robot_coordinate_ids_bind(const model_description_t* description_, robot_coordinate_ids_t* out_ids_);
static scene_result_t robot_instance_create(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, vec3f_t translate_, vec3f_t rotation_, robot_instance_t* out_robot_);

// Camera.
static scene_result_t sample_robot_camera_create(const flight_camera_key_bind_t* camera_key_binds_, int framebuffer_width_, int framebuffer_height_, mat4x4f_t* out_view_matrix_, mat4x4f_t* out_projection_matrix_, flight_camera_t** out_flight_camera_);

// Floor Grid Resource.
static scene_result_t floor_grid_mesh_initialize(renderer_frontend_t* renderer_frontend_, line_mesh_t* out_mesh_);

// Render Packet.
static scene_result_t render_packet_build(const sample_robot_t* sample_robot_, render_packet_t* packet_);

// Scene Vtable.
static const scene_vtable_t s_sample_robot_vtable = {
    .scene_create = sample_robot_create,
    .scene_destroy = sample_robot_destroy,
    .scene_draw = sample_robot_draw,
    .scene_update = sample_robot_update,
    .scene_is_valid = sample_robot_is_valid,
};

const scene_vtable_t* sample_robot_vtable_get(void) {
    return &s_sample_robot_vtable;
}

// TODO: リファクタリング
static scene_result_t sample_robot_create(renderer_frontend_t* renderer_frontend_, const void* scene_config_, const char* asset_root_path_, int framebuffer_width_, int framebuffer_height_, void** out_scene_concrete_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    render_packet_result_t ret_render_packet = RENDER_PACKET_INVALID_ARGUMENT;
    light_result_t ret_light = LIGHT_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;
    model_3d_result_t ret_model_3d = MODEL_3D_INVALID_ARGUMENT;

    const sample_robot_scene_config_t* scene_config = NULL;
    sample_robot_t* tmp_sample_robot = NULL;
    flight_camera_t* tmp_flight_camera = NULL;
    render_packet_t* tmp_render_packet = NULL;
    mat4x4f_t tmp_floor_grid_model_matrix = { 0 };

    mat4x4f_t tmp_view_matrix = { 0 };
    mat4x4f_t tmp_projection_matrix = { 0 };
    line_mesh_t tmp_floor_grid_mesh = { 0 };

    robot_instance_t tmp_robot1 = { 0 };
    robot_instance_t tmp_robot2 = { 0 };

    bool floor_grid_mesh_imported = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(scene_config_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_scene_concrete_, ret, SCENE_BAD_OPERATION);
    if(0 >= framebuffer_width_ || 0 >= framebuffer_height_) {
        ret = SCENE_INVALID_ARGUMENT;
        ERROR_MESSAGE("sample_robot_create(%s) - Provided framebuffer_width_ or framebuffer_height_ is not valid.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(sample_robot_t), GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION, (void**)&tmp_sample_robot);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = scene_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("sample_robot_create(%s) - general_allocator_allocate failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_create(16 * MIB, &tmp_render_packet);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("sample_robot_create(%s) - render_packet_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Camera.
    scene_config = (const sample_robot_scene_config_t*)scene_config_;
    ret = sample_robot_camera_create(scene_config->flight_camera_keybinds, framebuffer_width_, framebuffer_height_, &tmp_view_matrix, &tmp_projection_matrix, &tmp_flight_camera);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("sample_robot_create(%s) - sample_robot_camera_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Lighting.
    // NOTE: 設定値の意味
    // direction: 正面から少し斜め上の光で、面の違いが見やすい
    // color: 白色光。色による影響を除外できる
    // intensity: 明るさの計算と結果を比較しやすい
    ret_light = directional_light_initialize(vec3f_initialize(0.4f, 0.8f, 1.0f), vec3f_initialize(1.0f, 1.0f, 1.0f), 1.0f, &tmp_sample_robot->directional_light);
    if(LIGHT_SUCCESS != ret_light) {
        ret = scene_result_convert_light(ret_light);
        ERROR_MESSAGE("sample_robot_create(%s) - directional_light_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_light = ambient_light_initialize(vec3f_initialize(1.0f, 1.0f, 1.0f), 1.0f, &tmp_sample_robot->ambient_light);
    if(LIGHT_SUCCESS != ret_light) {
        ret = scene_result_convert_light(ret_light);
        ERROR_MESSAGE("sample_robot_create(%s) - ambient_light_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Sample Robot1.
    ret = robot_instance_create(renderer_frontend_, asset_root_path_, vec3f_initialize(-135.0f, 0.0f, -600.0f), vec3f_initialize(270.0f, 0.0f, 0.0f), &tmp_robot1);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("sample_robot_create(%s) - robot_instance_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Sample Robot2.
    ret = robot_instance_create(renderer_frontend_, asset_root_path_, vec3f_initialize(150.0f, 0.0f, -1000.0f), vec3f_initialize(270.0f, 0.0f, 0.0f), &tmp_robot2);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("sample_robot_create(%s) - robot_instance_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Floor Grid.
    ret = floor_grid_mesh_initialize(renderer_frontend_, &tmp_floor_grid_mesh);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("sample_robot_create(%s) - floor_grid_mesh_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    mat4f_identity(&tmp_floor_grid_model_matrix);
    floor_grid_mesh_imported = true;

    tmp_sample_robot->scene_config = *(const sample_robot_scene_config_t*)scene_config_;
    tmp_sample_robot->flight_camera = tmp_flight_camera;
    tmp_sample_robot->robot1 = tmp_robot1;
    tmp_sample_robot->robot2 = tmp_robot2;
    tmp_sample_robot->floor_grid_mesh = tmp_floor_grid_mesh;
    tmp_sample_robot->floor_grid_model_matrix = tmp_floor_grid_model_matrix;
    tmp_sample_robot->render_packet = tmp_render_packet;
    tmp_sample_robot->robot_animation_time = 0.0f;
    tmp_sample_robot->camera_speed = 100.0f;
    tmp_sample_robot->view_matrix = tmp_view_matrix;
    tmp_sample_robot->projection_matrix = tmp_projection_matrix;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!sample_robot_is_valid(tmp_sample_robot)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("sample_robot_create(%s) - Result validation failed for 'tmp_sample_robot'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_scene_concrete_ = (void*)tmp_sample_robot;
    tmp_sample_robot = NULL;
    tmp_robot1.model = NULL;
    tmp_robot2.model = NULL;
    tmp_flight_camera = NULL;
    tmp_render_packet = NULL;

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != renderer_frontend_ && floor_grid_mesh_imported) {
        ret_renderer_frontend = renderer_frontend_line_mesh_release(renderer_frontend_, &tmp_floor_grid_mesh);
        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("sample_robot_create(%s) - renderer_frontend_line_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_robot2.model) {
        ret_model_3d = untextured_model_destroy(renderer_frontend_, &tmp_robot2.model);
        if(MODEL_3D_SUCCESS != ret_model_3d) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("sample_robot_create(%s) - Robot instance rollback failed.", scene_result_to_str(ret));
            return ret;
        }
    }

    if(NULL != tmp_robot1.model) {
        ret_model_3d = untextured_model_destroy(renderer_frontend_, &tmp_robot1.model);
        if(MODEL_3D_SUCCESS != ret_model_3d) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("sample_robot_create(%s) - Robot instance rollback failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_render_packet) {
        render_packet_destroy(&tmp_render_packet);
    }
    if(NULL != tmp_flight_camera) {
        flight_camera_destroy(&tmp_flight_camera);
    }
    if(NULL != tmp_sample_robot) {
        general_allocator_free((void**)&tmp_sample_robot, GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION);
    }
    return ret;
}

// TODO: そのうちresult codeを返す形に変更する
static void sample_robot_destroy(renderer_frontend_t* renderer_frontend_, void** scene_concrete_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;
    model_3d_result_t ret_model_3d = MODEL_3D_INVALID_ARGUMENT;

    if(NULL == scene_concrete_ || NULL == *scene_concrete_ || NULL == renderer_frontend_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!sample_robot_is_valid(*scene_concrete_)) {
        ERROR_MESSAGE("sample_robot_destroy(%s) - Precondition validation failed for 'sample_robot'.", scene_result_to_str(SCENE_DATA_CORRUPTED));
        return;
    }
#endif
    sample_robot_t* sample_robot = (sample_robot_t*)(*scene_concrete_);

    ret_renderer_frontend = renderer_frontend_line_mesh_release(renderer_frontend_, &sample_robot->floor_grid_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("sample_robot_destroy(%s) - renderer_frontend_line_mesh_release failed.", scene_result_to_str(ret));
        return;
    }

    render_packet_destroy(&sample_robot->render_packet);
    flight_camera_destroy(&sample_robot->flight_camera);

    ret_model_3d = untextured_model_destroy(renderer_frontend_, &sample_robot->robot1.model);
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("sample_robot_destroy(%s) - untextured_model_destroy failed.", scene_result_to_str(ret));
        return;
    }

    ret_model_3d = untextured_model_destroy(renderer_frontend_, &sample_robot->robot2.model);
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("sample_robot_destroy(%s) - untextured_model_destroy failed.", scene_result_to_str(ret));
        return;
    }

    general_allocator_free((void**)scene_concrete_, GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION);
}

static scene_result_t sample_robot_update(
    void* scene_concrete_,
    const platform_event_view_t* event_view_,
    float delta_time_,
    bool window_resized_,
    int framebuffer_width_,
    int framebuffer_height_) {

    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    camera_result_t ret_camera = CAMERA_INVALID_ARGUMENT;

    sample_robot_t* sample_robot = NULL;

    float aspect = 0.0f;
    bool projection_changed = false;
    bool view_changed = false;

    IF_ARG_NULL_GOTO_CLEANUP(scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(event_view_, ret, SCENE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!sample_robot_is_valid(scene_concrete_)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("sample_robot_update(%s) - Precondition validation failed for 'scene_concrete_'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    sample_robot = (sample_robot_t*)scene_concrete_;

    ret = robot_animation_update(delta_time_, sample_robot);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("sample_robot_update(%s) - robot_animation_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    for(size_t i = 0; i != event_view_->keyboard_event_count; ++i) {
        ret_camera = flight_camera_command_update(sample_robot->flight_camera, &event_view_->keyboard_events[i]);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("sample_robot_update(%s) - flight_camera_command_update failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    ret_camera = flight_camera_command_execute(sample_robot->flight_camera, sample_robot->camera_speed, delta_time_, &view_changed);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("sample_robot_update(%s) - flight_camera_command_execute failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    if(window_resized_ && 0 < framebuffer_height_ && 0 < framebuffer_width_) { // window最小化等でframebuffer_heightが0の場合は視錐台の更新は行わない
        aspect = (float)framebuffer_width_ / (float)framebuffer_height_;
        ret_camera = flight_camera_viewing_frustum_update(sample_robot->flight_camera, s_default_fovy_degrees, aspect, s_default_near_clip, s_default_far_clip);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("sample_robot_update(%s) - flight_camera_viewing_frustum_update failed.", scene_result_to_str(ret));
            goto cleanup;
        }
        projection_changed = true;
    }

    if(view_changed) {
        ret_camera = flight_camera_view_matrix_get(sample_robot->flight_camera, &sample_robot->view_matrix);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("sample_robot_update(%s) - flight_camera_view_matrix_get failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    if(projection_changed) {
        ret_camera = flight_camera_perspective_matrix_get(sample_robot->flight_camera, &sample_robot->projection_matrix);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("sample_robot_update(%s) - flight_camera_perspective_matrix_get failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

static scene_result_t sample_robot_draw(void* scene_concrete_, renderer_frontend_t* renderer_frontend_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    sample_robot_t* sample_robot = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!sample_robot_is_valid(scene_concrete_)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("sample_robot_draw(%s) - Precondition validation failed for 'scene_concrete_'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    sample_robot = (sample_robot_t*)scene_concrete_;

    ret = render_packet_build(sample_robot, sample_robot->render_packet);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("sample_robot_draw(%s) - render_packet_build failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_untextured_mesh_render_update(renderer_frontend_, &sample_robot->view_matrix, &sample_robot->projection_matrix, &sample_robot->directional_light, &sample_robot->ambient_light);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("sample_robot_draw(%s) - renderer_frontend_untextured_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_line_mesh_render_update(renderer_frontend_, &sample_robot->view_matrix, &sample_robot->projection_matrix);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("sample_robot_draw(%s) - renderer_frontend_line_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_draw_packet(sample_robot->render_packet, renderer_frontend_);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("sample_robot_draw(%s) - renderer_frontend_draw_packet failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

// ChatGPT Generated
static bool sample_robot_is_valid(const void* scene_concrete_) {
    if(NULL == scene_concrete_) {
        return false;
    }

    return true;
}

// AI(Chat GPT) Generated.
static scene_result_t robot_animation_update(float delta_time_, sample_robot_t* sample_robot_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    model_3d_result_t ret_model_3d = MODEL_3D_INVALID_ARGUMENT;

    robot_instance_t* robot1 = NULL;
    robot_instance_t* robot2 = NULL;

    float next_animation_time = 0.0f;
    float left_finger_angle = 0.0f;

    IF_ARG_NULL_GOTO_CLEANUP(sample_robot_, ret, SCENE_INVALID_ARGUMENT);

    robot1 = &sample_robot_->robot1;
    robot2 = &sample_robot_->robot2;

    next_animation_time = sample_robot_->robot_animation_time + delta_time_;

    // Robot 1.

    // Base: continuous rotation (30 deg/sec).
    ret_model_3d = untextured_model_rotation_set(
        robot1->model,
        robot1->coordinate_ids.base_yaw,
        vec3f_initialize(0.0f, 0.0f, fmodf(30.0f * next_animation_time, 360.0f))
    );
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_animation_update(%s) - Failed to update robot1 base yaw.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Shoulder: smooth oscillation (-45 to 0 deg).
    ret_model_3d = untextured_model_rotation_set(
        robot1->model,
        robot1->coordinate_ids.shoulder_pitch,
        vec3f_initialize(0.0f, -22.5f + 22.5f * cosf(0.8f * next_animation_time), 0.0f)
    );
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_animation_update(%s) - Failed to update robot1 shoulder pitch.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Robot 2.

    // Wrist: continuous rotation (40 deg/sec).
    ret_model_3d = untextured_model_rotation_set(
        robot2->model,
        robot2->coordinate_ids.wrist_roll,
        vec3f_initialize(fmodf(40.0f * next_animation_time, 360.0f), 0.0f, 0.0f)
    );
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_animation_update(%s) - Failed to update robot2 wrist roll.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Elbow: smooth oscillation (-45 to 45 deg).
    ret_model_3d = untextured_model_rotation_set(
        robot2->model,
        robot2->coordinate_ids.elbow_pitch,
        vec3f_initialize(0.0f, 45.0f * sinf(0.6f * next_animation_time), 0.0f)
    );
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_animation_update(%s) - Failed to update robot2 elbow pitch.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Gripper: symmetric opening and closing.
    left_finger_angle = 22.5f * (1.0f - cosf(1.2f * next_animation_time));

    ret_model_3d = untextured_model_rotation_set(
        robot2->model,
        robot2->coordinate_ids.left_finger,
        vec3f_initialize(0.0f, 0.0f, left_finger_angle)
    );
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_animation_update(%s) - Failed to update robot2 left finger.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_model_3d = untextured_model_rotation_set(
        robot2->model,
        robot2->coordinate_ids.right_finger,
        vec3f_initialize(0.0f, 0.0f, -left_finger_angle)
    );
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_animation_update(%s) - Failed to update robot2 right finger.", scene_result_to_str(ret));
        goto cleanup;
    }

    sample_robot_->robot_animation_time = next_animation_time;

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

// AI(Chat GPT) Generated.
static scene_result_t robot_coordinate_ids_bind(const model_description_t* description_, robot_coordinate_ids_t* out_ids_) {

    robot_coordinate_ids_t tmp_ids = { 0 };

    const struct {
        const char* name;
        uint16_t* coordinate_id;
    } bindings[] = {
        { "base_yaw",       &tmp_ids.base_yaw },
        { "shoulder_pitch", &tmp_ids.shoulder_pitch },
        { "elbow_pitch",    &tmp_ids.elbow_pitch },
        { "wrist_roll",     &tmp_ids.wrist_roll },
        { "left_finger",    &tmp_ids.left_finger },
        { "right_finger",   &tmp_ids.right_finger },
        { "tcp",            &tmp_ids.tcp },
    };

    const size_t binding_count =
        sizeof(bindings) / sizeof(bindings[0]);

    if(NULL == description_ || NULL == out_ids_) {
        return SCENE_INVALID_ARGUMENT;
    }

    for(size_t i = 0; i != description_->coordinate_count; ++i) {
        const coordinate_description_t* coordinate =
            &description_->coordinate_descriptions[i];

        for(size_t j = 0; j != binding_count; ++j) {
            if(choco_string_is_equal(
                choco_string_c_str(coordinate->coordinate_name),
                bindings[j].name)) {

                if(0 != *bindings[j].coordinate_id) {
                    ERROR_MESSAGE(
                        "robot_coordinate_ids_bind - Duplicate coordinate name: %s.",
                        bindings[j].name
                    );
                    return SCENE_RUNTIME_ERROR;
                }

                *bindings[j].coordinate_id =
                    coordinate->coordinate_id;

                break;
            }
        }
    }

    for(size_t i = 0; i != binding_count; ++i) {
        if(0 == *bindings[i].coordinate_id) {
            ERROR_MESSAGE(
                "robot_coordinate_ids_bind - Coordinate not found: %s.",
                bindings[i].name
            );
            return SCENE_RUNTIME_ERROR;
        }
    }

    *out_ids_ = tmp_ids;

    return SCENE_SUCCESS;
}

static scene_result_t robot_instance_create(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, vec3f_t translate_, vec3f_t rotation_, robot_instance_t* out_robot_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    model_3d_result_t ret_model_3d = MODEL_3D_INVALID_ARGUMENT;

    untextured_model_t* tmp_model = NULL;
    model_description_t* tmp_description = NULL;
    robot_coordinate_ids_t tmp_ids = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_robot_, ret, SCENE_INVALID_ARGUMENT);

    ret_model_3d = untextured_model_create(renderer_frontend_, asset_root_path_, "sample_robot_scene/models", "robot_sample", true, vec4u8_initialize(255, 0, 0, 255), &tmp_model, &tmp_description);
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_instance_create(%s) - untextured_model_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = robot_coordinate_ids_bind(tmp_description, &tmp_ids);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("robot_instance_create(%s) - robot_coordinate_ids_bind failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    model_description_destroy(&tmp_description);

    ret_model_3d = untextured_model_translate_set(tmp_model, 0, translate_);    // coordinate_id = 0: root node
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_instance_create(%s) - untextured_model_translate_set failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_model_3d = untextured_model_rotation_set(tmp_model, 0, rotation_);
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("robot_instance_create(%s) - untextured_model_rotation_set failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    out_robot_->coordinate_ids = tmp_ids;
    out_robot_->model = tmp_model;
    tmp_model = NULL;

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_model) {
        ret_model_3d = untextured_model_destroy(renderer_frontend_, &tmp_model);
        if(MODEL_3D_SUCCESS != ret_model_3d) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("robot_instance_create(%s) - Model rollback failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }
    if(NULL != tmp_description) {
        model_description_destroy(&tmp_description);
    }
    return ret;
}

static scene_result_t sample_robot_camera_create(const flight_camera_key_bind_t* camera_key_binds_, int framebuffer_width_, int framebuffer_height_, mat4x4f_t* out_view_matrix_, mat4x4f_t* out_projection_matrix_, flight_camera_t** out_flight_camera_) {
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
        ERROR_MESSAGE("sample_robot_camera_create(%s) - Provided framebuffer_width_ or framebuffer_height_ is not valid.", scene_result_to_str(ret));
        goto cleanup;
    }

    aspect = (float)framebuffer_width_ / (float)framebuffer_height_;
    ret_camera = flight_camera_create(camera_key_binds_, s_default_fovy_degrees, aspect, s_default_near_clip, s_default_far_clip, &tmp_flight_camera);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("sample_robot_camera_create(%s) - flight_camera_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_camera = flight_camera_view_matrix_get(tmp_flight_camera, &tmp_view_matrix);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("sample_robot_camera_create(%s) - flight_camera_view_matrix_get failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_camera = flight_camera_perspective_matrix_get(tmp_flight_camera, &tmp_projection_matrix);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("sample_robot_camera_create(%s) - flight_camera_perspective_matrix_get failed.", scene_result_to_str(ret));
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

static scene_result_t floor_grid_mesh_initialize(renderer_frontend_t* renderer_frontend_, line_mesh_t* out_mesh_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;
    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    line_geometry_import_config_t* tmp_geometry_config = NULL;
    line_vertex_t* tmp_vertices = NULL;
    size_t tmp_vertex_count = 0;
    line_mesh_t tmp_mesh = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, SCENE_INVALID_ARGUMENT);

    ret_geometry = line_grid_geometry_vertices_create(LINE_GRID_PLANE_XZ, vec4u8_initialize(128, 128, 128, 255), vec3f_initialize(-500.0f, 0.0f, -1300.0f), vec3f_initialize(500.0f, 0.0f, 100.0f), 50.0f, &tmp_vertices, &tmp_vertex_count);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = scene_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("floor_grid_mesh_initialize(%s) - line_grid_geometry_vertices_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = line_geometry_import_config_create_for_vertex_import("sample_robot_floor_grid_line", tmp_vertices, tmp_vertex_count, &tmp_geometry_config);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("floor_grid_mesh_initialize(%s) - line_geometry_import_config_create_for_vertex_import failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_line_mesh_import_or_acquire(renderer_frontend_, tmp_geometry_config, &tmp_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("floor_grid_mesh_initialize(%s) - renderer_frontend_line_mesh_import_or_acquire failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    line_geometry_import_config_destroy(&tmp_geometry_config);
    line_grid_geometry_vertices_destroy(&tmp_vertices);

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }
    line_geometry_import_config_destroy(&tmp_geometry_config);
    if(NULL != tmp_vertices) {
        line_grid_geometry_vertices_destroy(&tmp_vertices);
    }
    return ret;
}

// AI(Chat GPT) Generated.
static scene_result_t render_packet_build(const sample_robot_t* sample_robot_, render_packet_t* packet_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    model_3d_result_t ret_model_3d = MODEL_3D_INVALID_ARGUMENT;
    render_packet_result_t ret_render_packet = RENDER_PACKET_INVALID_ARGUMENT;

    const bool show_debug_aabb = true;

    untextured_model_draw_request_count_t robot1_request_count = { 0 };
    untextured_model_draw_request_count_t robot2_request_count = { 0 };

    size_t untextured_mesh_count = 0;
    size_t line_mesh_count = 0;

    IF_ARG_NULL_GOTO_CLEANUP(sample_robot_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(packet_, ret, SCENE_INVALID_ARGUMENT);

    // Draw Request Counts.
    ret_model_3d = untextured_model_draw_request_count_get(sample_robot_->robot1.model, show_debug_aabb, &robot1_request_count);
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("render_packet_build(%s) - untextured_model_draw_request_count_get failed for robot1.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_model_3d = untextured_model_draw_request_count_get(sample_robot_->robot2.model, show_debug_aabb, &robot2_request_count);
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("render_packet_build(%s) - untextured_model_draw_request_count_get failed for robot2.", scene_result_to_str(ret));
        goto cleanup;
    }

    if(!size_add_checked(robot1_request_count.untextured_mesh_count, robot2_request_count.untextured_mesh_count, &untextured_mesh_count)) {
        ret = SCENE_OVERFLOW;
        ERROR_MESSAGE("render_packet_build(%s) - Untextured mesh count overflow.", scene_result_to_str(ret));
        goto cleanup;
    }

    if(!size_add_checked(robot1_request_count.line_mesh_count, robot2_request_count.line_mesh_count, &line_mesh_count)) {
        ret = SCENE_OVERFLOW;
        ERROR_MESSAGE("render_packet_build(%s) - Line mesh count overflow.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Floor Grid.
    if(!size_add_checked(line_mesh_count, 1, &line_mesh_count)) {
        ret = SCENE_OVERFLOW;
        ERROR_MESSAGE("render_packet_build(%s) - Line mesh count overflow.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Render Packet Initialization.
    render_packet_deinitialize(packet_);

    ret_render_packet = render_packet_initialize(line_mesh_count, 0, 0, untextured_mesh_count, 0, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Robot Models.
    ret_model_3d = untextured_model_render_packet_push(sample_robot_->robot1.model, show_debug_aabb, packet_);
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("render_packet_build(%s) - untextured_model_render_packet_push failed for robot1.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_model_3d = untextured_model_render_packet_push(sample_robot_->robot2.model, show_debug_aabb, packet_);
    if(MODEL_3D_SUCCESS != ret_model_3d) {
        ret = scene_result_convert_model_3d(ret_model_3d);
        ERROR_MESSAGE("render_packet_build(%s) - untextured_model_render_packet_push failed for robot2.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Floor Grid.
    ret_render_packet = render_packet_line_mesh_push(&sample_robot_->floor_grid_mesh, &sample_robot_->floor_grid_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_line_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}
