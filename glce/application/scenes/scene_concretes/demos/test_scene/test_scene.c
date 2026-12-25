// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "application/scenes/scene_concretes/demos/test_scene/test_scene.h"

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

#include "engine/systems/renderer/resources/meshes/static_point_mesh.h"
#include "engine/systems/renderer/resources/meshes/dynamic_point_mesh.h"
#include "engine/systems/renderer/resources/meshes/ui_mesh.h"
#include "engine/systems/renderer/resources/meshes/ui_text_mesh.h"
#include "engine/systems/renderer/resources/meshes/textured_mesh.h"

#include "engine/systems/renderer/resources/pipelines/import_configs/static_point_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/ui_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/texture_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/textured_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/phong_material_import_config.h"

#include "engine/systems/renderer/render_packet/render_packet.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/point_mesh_resource_operation.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/ui_mesh_resource_operation.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/textured_mesh_resource_operation.h"

#include "engine/systems/renderer/renderer_frontend/mesh_renderers/point_mesh_renderer.h"
#include "engine/systems/renderer/renderer_frontend/mesh_renderers/ui_mesh_renderer.h"
#include "engine/systems/renderer/renderer_frontend/mesh_renderers/textured_mesh_renderer.h"
#include "engine/systems/renderer/renderer_frontend/renderer_frontend.h"

#include "application/scenes/core/scene_types.h"
#include "application/scenes/core/scene_err_utils.h"

/**
 * @brief 模擬LiDAR点群の生成および保持容量に関する定数。
 * @note AI(ChatGPT) Generated
 */
enum {
    DYNAMIC_POINT_MESH_COUNT = 2,                                                       /**< 同時に描画するDynamic Point Mesh数 */
    DYNAMIC_POINT_COLUMNS = 32,                                                         /**< 水平方向の候補Beam数 */
    DYNAMIC_POINT_ROWS = 16,                                                            /**< 垂直方向の候補Beam数 */
    DYNAMIC_POINT_CAPACITY = DYNAMIC_POINT_COLUMNS * DYNAMIC_POINT_ROWS,                /**< 1 Meshあたりの最大保持点数 */
    DYNAMIC_POINT_MIN_COUNT = 64,                                                       /**< 1 Meshあたりの最小生成点数 */
    DYNAMIC_POINT_COUNT_PERIOD = DYNAMIC_POINT_CAPACITY - DYNAMIC_POINT_MIN_COUNT + 1,  /**< 点数の変動に使用するFrame Indexの周期 */
};

typedef struct {
    float delta_time;

    // UI Mesh.
    ui_mesh_t large_icon_ui_mesh;
    ui_mesh_t small_icon_ui_mesh;
    ui_mesh_t solid_color_ui_mesh_large;
    ui_mesh_t solid_color_ui_mesh_small;

    ui_mesh_t builtin_ui_mesh_large;
    ui_mesh_t builtin_ui_mesh_small;

    mat4x4f_t large_icon_ui_mesh_model_matrix;
    mat4x4f_t small_icon_ui_mesh_model_matrix;
    mat4x4f_t solid_color_ui_mesh_large_model_matrix;
    mat4x4f_t solid_color_ui_mesh_small_model_matrix;
    mat4x4f_t builtin_ui_mesh_large_model_matrix;
    mat4x4f_t builtin_ui_mesh_small_model_matrix;

    // UI Text Mesh.
    static_ui_text_mesh_t text_8x16_mesh;
    uint16_t font_id_8x16;
    uint16_t font_id_12x24;
    mat4x4f_t text_view_matrix;
    mat4x4f_t text_projection_matrix;

    // Point Mesh.
    static_point_mesh_t point_mesh;
    mat4x4f_t point_mesh_model_matrix;

    // Dynamic Point Mesh.
    float dynamic_point_phase;
    size_t dynamic_point_frame_index;
    size_t dynamic_point_counts[DYNAMIC_POINT_MESH_COUNT];
    point_vertex_t dynamic_point_vertices[DYNAMIC_POINT_MESH_COUNT][DYNAMIC_POINT_CAPACITY];

    // Textured Mesh.
    textured_mesh_t cube_mesh;
    mat4x4f_t cube_model_matrix;
    float cube_rotation_angle;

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
} test_scene_t;

static const float s_default_fovy_degrees = 45.0f;
static const float s_default_near_clip = 0.1f;
static const float s_default_far_clip = 3000.0f;

// Vtable Functions.
static scene_result_t test_scene_create(renderer_frontend_t* renderer_frontend_, const void* scene_config_, const char* asset_root_path_, int framebuffer_width_, int framebuffer_height_, void** out_scene_concrete_);
static void test_scene_destroy(renderer_frontend_t* renderer_frontend_, void** scene_concrete_);
static scene_result_t test_scene_update(void* scene_concrete_, const platform_event_view_t* event_view_, float delta_time_, bool window_resized_, int framebuffer_width_, int framebuffer_height_);
static scene_result_t test_scene_draw(void* scene_concrete_, renderer_frontend_t* renderer_frontend_);
static bool test_scene_is_valid(const void* scene_concrete_);

// UI Mesh Rendering
static scene_result_t ui_mesh_initialize_from_file(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, const char* geometry_resource_name_, const char* texture_resource_name_, ui_mesh_t* out_mesh_);
static scene_result_t ui_mesh_initialize_from_solid_color(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, const char* geometry_resource_name_, const char* texture_resource_name_, uint8_t red_, uint8_t green_, uint8_t blue_, ui_mesh_t* out_mesh_);
static scene_result_t ui_mesh_initialize_from_builtin(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, const char* geometry_resource_name_, uint16_t builtin_texture_id_, ui_mesh_t* out_mesh_);

// Static Point Rendering
static scene_result_t static_point_mesh_initialize(renderer_frontend_t* renderer_frontend_, static_point_mesh_t* out_mesh_);

// Dynamic Point Rendering(Temporary)
static scene_result_t dynamic_point_draw(const test_scene_t* test_scene_, renderer_frontend_t* renderer_frontend_);
static void dynamic_point_vertices_update(test_scene_t* test_scene_);

// Text Rendering(Temporary).
static scene_result_t ui_text_draw(const test_scene_t* test_scene_, renderer_frontend_t* renderer_frontend_);

// Textured Mesh Rendering
static scene_result_t cube_mesh_initialize(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, textured_mesh_t* out_mesh_);

// Camera.
static scene_result_t test_scene_camera_create(const flight_camera_key_bind_t* camera_key_binds_, int framebuffer_width_, int framebuffer_height_, mat4x4f_t* out_view_matrix_, mat4x4f_t* out_projection_matrix_, flight_camera_t** out_flight_camera_);

// Render Packet.
static scene_result_t render_packet_build(const test_scene_t* test_scene_, render_packet_t* packet_);

static scene_result_t point_vertices_create(point_vertex_t** out_vertices_, size_t* out_vertex_count_);
static void point_vertices_destroy(point_vertex_t** vertices_);

static const scene_vtable_t s_test_scene_vtable = {
    .scene_create = test_scene_create,
    .scene_destroy = test_scene_destroy,
    .scene_draw = test_scene_draw,
    .scene_update = test_scene_update,
    .scene_is_valid = test_scene_is_valid,
};

const scene_vtable_t* test_scene_vtable_get(void) {
    return &s_test_scene_vtable;
}

static scene_result_t test_scene_create(renderer_frontend_t* renderer_frontend_, const void* scene_config_, const char* asset_root_path_, int framebuffer_width_, int framebuffer_height_, void** out_scene_concrete_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    render_packet_result_t ret_render_packet = RENDER_PACKET_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;
    light_result_t ret_light = LIGHT_INVALID_ARGUMENT;

    const test_scene_config_t* scene_config = NULL;
    test_scene_t* tmp_test_scene = NULL;
    flight_camera_t* tmp_flight_camera = NULL;
    render_packet_t* tmp_render_packet = NULL;

    bool point_mesh_imported = false;
    bool large_icon_ui_mesh_imported = false;
    bool small_icon_ui_mesh_imported = false;
    bool solid_color_ui_mesh_large_imported = false;
    bool solid_color_ui_mesh_small_imported = false;
    bool font_8x16_imported = false;
    bool font_12x24_imported = false;
    bool mesh_8x16_imported = false;
    bool builtin_ui_mesh_large_imported = false;
    bool builtin_ui_mesh_small_imported = false;
    bool cube_mesh_imported = false;

    const char* const text = "Hello GLCE(Static)";
    vec2f_t positions_8x16[1];

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(scene_config_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_scene_concrete_, ret, SCENE_BAD_OPERATION);
    if(0 >= framebuffer_width_ || 0 >= framebuffer_height_) {
        ret = SCENE_INVALID_ARGUMENT;
        ERROR_MESSAGE("test_scene_create(%s) - Provided framebuffer_width_ or framebuffer_height_ is not valid.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(test_scene_t), GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION, (void**)&tmp_test_scene);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = scene_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("test_scene_create(%s) - general_allocator_allocate failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_create(16 * MIB, &tmp_render_packet);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("test_scene_create(%s) - render_packet_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Camera.
    scene_config = (const test_scene_config_t*)scene_config_;
    ret = test_scene_camera_create(scene_config->flight_camera_keybinds, framebuffer_width_, framebuffer_height_, &tmp_test_scene->view_matrix, &tmp_test_scene->projection_matrix, &tmp_flight_camera);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - test_scene_camera_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Static Point Mesh.
    ret = static_point_mesh_initialize(renderer_frontend_, &tmp_test_scene->point_mesh);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - static_point_mesh_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    point_mesh_imported = true;
    mat4f_identity(&tmp_test_scene->point_mesh_model_matrix);

    // Textured Mesh.
    ret = cube_mesh_initialize(renderer_frontend_, asset_root_path_, &tmp_test_scene->cube_mesh);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - cube_mesh_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    cube_mesh_imported = true;
    tmp_test_scene->cube_rotation_angle = 0.0f;
    mat4f_identity(&tmp_test_scene->cube_model_matrix);

    // Textures.
    ret = ui_mesh_initialize_from_file(renderer_frontend_, asset_root_path_, "large_icon", "frog_512", &tmp_test_scene->large_icon_ui_mesh);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - Large icon initialization failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    mat4f_identity(&tmp_test_scene->large_icon_ui_mesh_model_matrix);
    large_icon_ui_mesh_imported = true;

    ret = ui_mesh_initialize_from_file(renderer_frontend_, asset_root_path_, "small_icon", "rabbit_512", &tmp_test_scene->small_icon_ui_mesh);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - Small icon initialization failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    mat4f_identity(&tmp_test_scene->small_icon_ui_mesh_model_matrix);
    mat4f_translation(vec3f_initialize(3.0f, 0.0f, 0.0f), &tmp_test_scene->small_icon_ui_mesh_model_matrix);
    small_icon_ui_mesh_imported = true;

    ret = ui_mesh_initialize_from_solid_color(renderer_frontend_, asset_root_path_, "large_icon", "test_solid_amber", 232, 155, 69, &tmp_test_scene->solid_color_ui_mesh_large);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - Large solid color mesh initialization failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    mat4f_identity(&tmp_test_scene->solid_color_ui_mesh_large_model_matrix);
    mat4f_translation(vec3f_initialize(0.0f, 3.0f, 0.0f), &tmp_test_scene->solid_color_ui_mesh_large_model_matrix);
    solid_color_ui_mesh_large_imported = true;

    ret = ui_mesh_initialize_from_solid_color(renderer_frontend_, asset_root_path_, "small_icon", "test_solid_turquoise", 69, 184, 176, &tmp_test_scene->solid_color_ui_mesh_small);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - Small solid color mesh initialization failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    mat4f_identity(&tmp_test_scene->solid_color_ui_mesh_small_model_matrix);
    mat4f_translation(vec3f_initialize(3.0f, 3.0f, 0.0f), &tmp_test_scene->solid_color_ui_mesh_small_model_matrix);
    solid_color_ui_mesh_small_imported = true;

    ret = ui_mesh_initialize_from_builtin(renderer_frontend_, asset_root_path_, "large_icon", BUILTIN_TEXTURE_ID_RED, &tmp_test_scene->builtin_ui_mesh_large);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - Large builtin mesh initialization failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    builtin_ui_mesh_large_imported = true;
    mat4f_identity(&tmp_test_scene->builtin_ui_mesh_large_model_matrix);
    mat4f_translation(vec3f_initialize(6.0f, 0.0f, 0.0f), &tmp_test_scene->builtin_ui_mesh_large_model_matrix);

    ret = ui_mesh_initialize_from_builtin(renderer_frontend_, asset_root_path_, "small_icon", BUILTIN_TEXTURE_ID_FLAT_NORMAL, &tmp_test_scene->builtin_ui_mesh_small);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_create(%s) - Small builtin mesh initialization failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    builtin_ui_mesh_small_imported = true;
    mat4f_identity(&tmp_test_scene->builtin_ui_mesh_small_model_matrix);
    mat4f_translation(vec3f_initialize(6.0f, 3.0f, 0.0f), &tmp_test_scene->builtin_ui_mesh_small_model_matrix);

    // Text
    ret_renderer_frontend = renderer_frontend_font_import(renderer_frontend_, "spleen", 8, 16, &tmp_test_scene->font_id_8x16);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_font_import failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    font_8x16_imported = true;

    ret_renderer_frontend = renderer_frontend_font_import(renderer_frontend_, "spleen", 12, 24, &tmp_test_scene->font_id_12x24);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_font_import failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    font_12x24_imported = true;

    positions_8x16[0] = vec2f_initialize(20.0f, 20.0f);
    ret_renderer_frontend = renderer_frontend_static_ui_text_mesh_import(renderer_frontend_, tmp_test_scene->font_id_8x16, 1, &text, positions_8x16, vec4u8_initialize(0, 255, 0, 255), &tmp_test_scene->text_8x16_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_static_ui_text_mesh_import failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    mesh_8x16_imported = true;

    // Lighting.
    // NOTE: 設定値の意味
    // direction: 正面から少し斜め上の光で、面の違いが見やすい
    // color: 白色光。色による影響を除外できる
    // intensity: 明るさの計算と結果を比較しやすい
    ret_light = directional_light_initialize(vec3f_initialize(0.4f, 0.8f, 1.0f), vec3f_initialize(1.0f, 1.0f, 1.0f), 1.0f, &tmp_test_scene->directional_light);
    if(LIGHT_SUCCESS != ret_light) {
        ret = scene_result_convert_light(ret_light);
        ERROR_MESSAGE("test_scene_create(%s) - directional_light_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_light = ambient_light_initialize(vec3f_initialize(1.0f, 1.0f, 1.0f), 1.0f, &tmp_test_scene->ambient_light);
    if(LIGHT_SUCCESS != ret_light) {
        ret = scene_result_convert_light(ret_light);
        ERROR_MESSAGE("test_scene_create(%s) - ambient_light_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    mat4f_identity(&tmp_test_scene->text_view_matrix);
    mat4f_identity(&tmp_test_scene->text_projection_matrix);

    tmp_test_scene->text_projection_matrix.elem[0] = 2.0f / 1024.0f;
    tmp_test_scene->text_projection_matrix.elem[5] = 2.0f / 768.0f;
    tmp_test_scene->text_projection_matrix.elem[3] = -1.0f;
    tmp_test_scene->text_projection_matrix.elem[7] = -1.0f;

    tmp_test_scene->flight_camera = tmp_flight_camera;
    tmp_test_scene->camera_speed = 10.0f;
    tmp_test_scene->render_packet = tmp_render_packet;

    tmp_test_scene->delta_time = 0.0f;
    tmp_test_scene->dynamic_point_phase = 0.0f;
    tmp_test_scene->dynamic_point_frame_index = 0;

    dynamic_point_vertices_update(tmp_test_scene);

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!test_scene_is_valid(tmp_test_scene)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_create(%s) - Result validation failed for 'tmp_test_scene'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_scene_concrete_ = (void*)tmp_test_scene;
    scene_config = NULL;
    tmp_test_scene = NULL;
    tmp_flight_camera = NULL;
    tmp_render_packet = NULL;

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }
    if(mesh_8x16_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_static_ui_text_mesh_release(renderer_frontend_, &tmp_test_scene->text_8x16_mesh)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_static_ui_text_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(font_12x24_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_font_release(renderer_frontend_, tmp_test_scene->font_id_12x24)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_font_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(font_8x16_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_font_release(renderer_frontend_, tmp_test_scene->font_id_8x16)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_font_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(builtin_ui_mesh_small_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_ui_mesh_release(renderer_frontend_, &tmp_test_scene->builtin_ui_mesh_small)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }

    if(builtin_ui_mesh_large_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_ui_mesh_release(renderer_frontend_, &tmp_test_scene->builtin_ui_mesh_large)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(large_icon_ui_mesh_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_ui_mesh_release(renderer_frontend_, &tmp_test_scene->large_icon_ui_mesh)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(small_icon_ui_mesh_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_ui_mesh_release(renderer_frontend_, &tmp_test_scene->small_icon_ui_mesh)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(solid_color_ui_mesh_large_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_ui_mesh_release(renderer_frontend_, &tmp_test_scene->solid_color_ui_mesh_large)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(solid_color_ui_mesh_small_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_ui_mesh_release(renderer_frontend_, &tmp_test_scene->solid_color_ui_mesh_small)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(cube_mesh_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_textured_mesh_release(renderer_frontend_, &tmp_test_scene->cube_mesh)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_textured_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(point_mesh_imported) {
        if(RENDERER_FRONTEND_SUCCESS != renderer_frontend_static_point_mesh_release(renderer_frontend_, &tmp_test_scene->point_mesh)) {
            ret = SCENE_DATA_CORRUPTED;
            ERROR_MESSAGE("test_scene_create(%s) - renderer_frontend_static_point_mesh_release failed.", scene_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_render_packet) {
        render_packet_destroy(&tmp_render_packet);
    }
    if(NULL != tmp_flight_camera) {
        flight_camera_destroy(&tmp_flight_camera);
    }
    if(NULL != tmp_test_scene) {
        general_allocator_free((void**)&tmp_test_scene, GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION);
    }
    return ret;
}

static void test_scene_destroy(renderer_frontend_t* renderer_frontend_, void** scene_concrete_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    if(NULL == scene_concrete_ || NULL == *scene_concrete_ || NULL == renderer_frontend_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!test_scene_is_valid(*scene_concrete_)) {
        ERROR_MESSAGE("test_scene_destroy(%s) - Precondition validation failed for 'scene_concrete_'.", scene_result_to_str(SCENE_DATA_CORRUPTED));
        return;
    }
#endif
    test_scene_t* test_scene = (test_scene_t*)(*scene_concrete_);

    ret_renderer_frontend = renderer_frontend_static_ui_text_mesh_release(renderer_frontend_, &test_scene->text_8x16_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_static_ui_text_mesh_release failed.", scene_result_to_str(ret));
        return;
    }

    ret_renderer_frontend = renderer_frontend_font_release(renderer_frontend_, test_scene->font_id_12x24);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_font_release failed.", scene_result_to_str(ret));
        return;
    }
    ret_renderer_frontend = renderer_frontend_font_release(renderer_frontend_, test_scene->font_id_8x16);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_font_release failed.", scene_result_to_str(ret));
        return;
    }

    ret_renderer_frontend = renderer_frontend_textured_mesh_release(renderer_frontend_, &test_scene->cube_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_textured_mesh_release failed.", scene_result_to_str(ret));
        return;
    }

    ret_renderer_frontend = renderer_frontend_static_point_mesh_release(renderer_frontend_, &test_scene->point_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_static_point_mesh_release failed.", scene_result_to_str(ret));
        return;
    }

    ret_renderer_frontend = renderer_frontend_ui_mesh_release(renderer_frontend_, &test_scene->builtin_ui_mesh_large);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
        return;
    }
    ret_renderer_frontend = renderer_frontend_ui_mesh_release(renderer_frontend_, &test_scene->builtin_ui_mesh_small);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
        return;
    }

    ret_renderer_frontend = renderer_frontend_ui_mesh_release(renderer_frontend_, &test_scene->large_icon_ui_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
        return;
    }
    ret_renderer_frontend = renderer_frontend_ui_mesh_release(renderer_frontend_, &test_scene->small_icon_ui_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
        return;
    }
    ret_renderer_frontend = renderer_frontend_ui_mesh_release(renderer_frontend_, &test_scene->solid_color_ui_mesh_large);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
        return;
    }
    ret_renderer_frontend = renderer_frontend_ui_mesh_release(renderer_frontend_, &test_scene->solid_color_ui_mesh_small);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_destroy(%s) - renderer_frontend_ui_mesh_release failed.", scene_result_to_str(ret));
        return;
    }

    render_packet_destroy(&test_scene->render_packet);
    flight_camera_destroy(&test_scene->flight_camera);

    general_allocator_free((void**)scene_concrete_, GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION);
}

static scene_result_t test_scene_update(void* scene_concrete_, const platform_event_view_t* event_view_, float delta_time_, bool window_resized_, int framebuffer_width_, int framebuffer_height_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    camera_result_t ret_camera = CAMERA_INVALID_ARGUMENT;

    test_scene_t* test_scene = NULL;

    float aspect = 0.0f;
    bool projection_changed = false;
    bool view_changed = false;

    IF_ARG_NULL_GOTO_CLEANUP(scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(event_view_, ret, SCENE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!test_scene_is_valid(scene_concrete_)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_update(%s) - Precondition validation failed for 'scene_concrete_'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    test_scene = (test_scene_t*)scene_concrete_;

    for(size_t i = 0; i != event_view_->keyboard_event_count; ++i) {
        ret_camera = flight_camera_command_update(test_scene->flight_camera, &event_view_->keyboard_events[i]);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("test_scene_update(%s) - flight_camera_command_update failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    ret_camera = flight_camera_command_execute(test_scene->flight_camera, test_scene->camera_speed, delta_time_, &view_changed);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("test_scene_update(%s) - flight_camera_command_execute failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    if(window_resized_ && 0 < framebuffer_height_ && 0 < framebuffer_width_) { // window最小化等でframebuffer_heightが0の場合は視錐台の更新は行わない
        aspect = (float)framebuffer_width_ / (float)framebuffer_height_;
        ret_camera = flight_camera_viewing_frustum_update(test_scene->flight_camera, s_default_fovy_degrees, aspect, s_default_near_clip, s_default_far_clip);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("test_scene_update(%s) - flight_camera_viewing_frustum_update failed.", scene_result_to_str(ret));
            goto cleanup;
        }
        projection_changed = true;
    }

    if(view_changed) {
        ret_camera = flight_camera_view_matrix_get(test_scene->flight_camera, &test_scene->view_matrix);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("test_scene_update(%s) - flight_camera_view_matrix_get failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    if(projection_changed) {
        ret_camera = flight_camera_perspective_matrix_get(test_scene->flight_camera, &test_scene->projection_matrix);
        if(CAMERA_SUCCESS != ret_camera) {
            ret = scene_result_convert_camera(ret_camera);
            ERROR_MESSAGE("test_scene_update(%s) - flight_camera_perspective_matrix_get failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    // 波の位相角を角速度2 rad/sで更新する。
    // 位相角の増大による浮動小数点精度の低下を防ぐため、
    // 2πを周期として位相角を循環させる。
    test_scene->dynamic_point_phase = fmodf(test_scene->dynamic_point_phase + 2.0f * delta_time_, 6.2831853f);

    // 点数・反射強度を毎Frame変化させるためのIndexを更新する。
    test_scene->dynamic_point_frame_index = (test_scene->dynamic_point_frame_index + 1) % DYNAMIC_POINT_COUNT_PERIOD;

    test_scene->cube_rotation_angle = fmodf(test_scene->cube_rotation_angle + 30.0f * delta_time_, 360.0f);
    mat4f_rot_xyz(float_deg_to_rad(test_scene->cube_rotation_angle), float_deg_to_rad(test_scene->cube_rotation_angle * 2.0f), 0.0f, &test_scene->cube_model_matrix);

    dynamic_point_vertices_update(test_scene);

    test_scene->delta_time = delta_time_;

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

static scene_result_t test_scene_draw(void* scene_concrete_, renderer_frontend_t* renderer_frontend_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    test_scene_t* test_scene = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(scene_concrete_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!test_scene_is_valid(scene_concrete_)) {
        ret = SCENE_DATA_CORRUPTED;
        ERROR_MESSAGE("test_scene_draw(%s) - Precondition validation failed for 'scene_concrete_'.", scene_result_to_str(ret));
        goto cleanup;
    }
#endif

    test_scene = (test_scene_t*)scene_concrete_;

    ret = render_packet_build(test_scene, test_scene->render_packet);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_draw(%s) - render_packet_build failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_point_mesh_render_update(renderer_frontend_, &test_scene->view_matrix, &test_scene->projection_matrix);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("test_scene_draw(%s) - renderer_frontend_point_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_ui_mesh_render_update(renderer_frontend_, &test_scene->view_matrix, &test_scene->projection_matrix);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("test_scene_draw(%s) - renderer_frontend_ui_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_textured_mesh_render_update(renderer_frontend_, &test_scene->view_matrix, &test_scene->projection_matrix, &test_scene->directional_light, &test_scene->ambient_light);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("test_scene_draw(%s) - renderer_frontend_textured_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_draw_packet(test_scene->render_packet, renderer_frontend_);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("test_scene_draw(%s) - renderer_frontend_draw_packet failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = dynamic_point_draw(test_scene, renderer_frontend_);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_draw(%s) - dynamic_point_draw failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = ui_text_draw(test_scene, renderer_frontend_);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("test_scene_draw(%s) - ui_text_draw failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

static bool test_scene_is_valid(const void* scene_concrete_) {
    if(NULL == scene_concrete_) {
        return false;
    }
    return true;
}

// AI(ChatGPT) Generated.
static scene_result_t ui_mesh_initialize_from_file(
    renderer_frontend_t* renderer_frontend_,
    const char* asset_root_path_,
    const char* geometry_resource_name_,
    const char* texture_resource_name_,
    ui_mesh_t* out_mesh_) {

    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline =
        RESOURCE_PIPELINE_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend =
        RENDERER_FRONTEND_INVALID_ARGUMENT;

    ui_geometry_import_config_t* tmp_geometry_config = NULL;
    texture_import_config_t* tmp_texture_config = NULL;

    ui_mesh_t tmp_mesh = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(
        renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(
        out_mesh_, ret, SCENE_INVALID_ARGUMENT);

    // Geometry Import Config.
    ret_resource_pipeline =
        ui_geometry_import_config_create_for_file_import(
            geometry_resource_name_,
            asset_root_path_,
            "test_scene/geometries",
            geometry_resource_name_,
            "ui_geom",
            &tmp_geometry_config);

    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(
            ret_resource_pipeline);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_file(%s) - "
            "Geometry import config creation failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    // Texture Import Config.
    ret_resource_pipeline =
        texture_import_config_create_for_file_import(
            texture_resource_name_,
            asset_root_path_,
            "test_scene/textures",
            texture_resource_name_,
            "bmp",
            &tmp_texture_config);

    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(
            ret_resource_pipeline);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_file(%s) - "
            "Texture import config creation failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    // Mesh Import / Acquire.
    ret_renderer_frontend =
        renderer_frontend_ui_mesh_import_or_acquire(
            renderer_frontend_,
            tmp_geometry_config,
            tmp_texture_config,
            &tmp_mesh);

    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(
            ret_renderer_frontend);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_file(%s) - "
            "renderer_frontend_ui_mesh_import_or_acquire failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    texture_import_config_destroy(&tmp_texture_config);
    ui_geometry_import_config_destroy(&tmp_geometry_config);

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }

    texture_import_config_destroy(&tmp_texture_config);
    ui_geometry_import_config_destroy(&tmp_geometry_config);

    return ret;
}

// AI(ChatGPT) Generated.
static scene_result_t ui_mesh_initialize_from_solid_color(
    renderer_frontend_t* renderer_frontend_,
    const char* asset_root_path_,
    const char* geometry_resource_name_,
    const char* texture_resource_name_,
    uint8_t red_,
    uint8_t green_,
    uint8_t blue_,
    ui_mesh_t* out_mesh_) {

    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline =
        RESOURCE_PIPELINE_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend =
        RENDERER_FRONTEND_INVALID_ARGUMENT;

    ui_geometry_import_config_t* tmp_geometry_config = NULL;
    texture_import_config_t* tmp_texture_config = NULL;

    ui_mesh_t tmp_mesh = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(
        renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(
        out_mesh_, ret, SCENE_INVALID_ARGUMENT);

    // Geometry Import Config.
    ret_resource_pipeline =
        ui_geometry_import_config_create_for_file_import(
            geometry_resource_name_,
            asset_root_path_,
            "test_scene/geometries",
            geometry_resource_name_,
            "ui_geom",
            &tmp_geometry_config);

    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(
            ret_resource_pipeline);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_solid_color(%s) - "
            "Geometry import config creation failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    // Texture Import Config.
    ret_resource_pipeline =
    texture_import_config_create_for_solid_color_import(
        texture_resource_name_,
        red_,
        green_,
        blue_,
        &tmp_texture_config);

    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(
            ret_resource_pipeline);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_solid_color(%s) - "
            "Texture import config creation failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    // Mesh Import / Acquire.
    ret_renderer_frontend =
        renderer_frontend_ui_mesh_import_or_acquire(
            renderer_frontend_,
            tmp_geometry_config,
            tmp_texture_config,
            &tmp_mesh);

    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(
            ret_renderer_frontend);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_solid_color(%s) - "
            "renderer_frontend_ui_mesh_import_or_acquire failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    texture_import_config_destroy(&tmp_texture_config);
    ui_geometry_import_config_destroy(&tmp_geometry_config);

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }

    texture_import_config_destroy(&tmp_texture_config);
    ui_geometry_import_config_destroy(&tmp_geometry_config);

    return ret;
}

// AI(ChatGPT) Generated.
static scene_result_t ui_mesh_initialize_from_builtin(
    renderer_frontend_t* renderer_frontend_,
    const char* asset_root_path_,
    const char* geometry_resource_name_,
    uint16_t builtin_texture_id_,
    ui_mesh_t* out_mesh_) {

    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline =
        RESOURCE_PIPELINE_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend =
        RENDERER_FRONTEND_INVALID_ARGUMENT;

    ui_geometry_import_config_t* tmp_geometry_config = NULL;
    texture_import_config_t* tmp_texture_config = NULL;

    ui_mesh_t tmp_mesh = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(
        renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(
        out_mesh_, ret, SCENE_INVALID_ARGUMENT);

    // Geometry Import Config.
    ret_resource_pipeline =
        ui_geometry_import_config_create_for_file_import(
            geometry_resource_name_,
            asset_root_path_,
            "test_scene/geometries",
            geometry_resource_name_,
            "ui_geom",
            &tmp_geometry_config);

    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(
            ret_resource_pipeline);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_builtin(%s) - "
            "Geometry import config creation failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    // Texture Import Config.
    ret_resource_pipeline =
        texture_import_config_create_for_builtin_import(
            builtin_texture_id_,
            &tmp_texture_config);

    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(
            ret_resource_pipeline);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_builtin(%s) - "
            "Texture import config creation failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    // Mesh Import / Acquire.
    ret_renderer_frontend =
        renderer_frontend_ui_mesh_import_or_acquire(
            renderer_frontend_,
            tmp_geometry_config,
            tmp_texture_config,
            &tmp_mesh);

    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(
            ret_renderer_frontend);
        ERROR_MESSAGE(
            "ui_mesh_initialize_from_builtin(%s) - "
            "renderer_frontend_ui_mesh_import_or_acquire failed.",
            scene_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    texture_import_config_destroy(&tmp_texture_config);
    ui_geometry_import_config_destroy(&tmp_geometry_config);

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }

    texture_import_config_destroy(&tmp_texture_config);
    ui_geometry_import_config_destroy(&tmp_geometry_config);

    return ret;
}

static scene_result_t static_point_mesh_initialize(renderer_frontend_t* renderer_frontend_, static_point_mesh_t* out_mesh_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    static_point_geometry_import_config_t* tmp_geometry_config = NULL;
    point_vertex_t* tmp_vertices = NULL;
    size_t tmp_vertex_count = 0;
    static_point_mesh_t tmp_mesh = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, SCENE_INVALID_ARGUMENT);

    ret = point_vertices_create(&tmp_vertices, &tmp_vertex_count);
    if(SCENE_SUCCESS != ret) {
        ERROR_MESSAGE("static_point_mesh_initialize(%s) - point_vertices_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = static_point_geometry_import_config_create_for_vertex_import("test_points", tmp_vertices, tmp_vertex_count, false, &tmp_geometry_config);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("static_point_mesh_initialize(%s) - Import config creation failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_static_point_mesh_import_or_acquire(renderer_frontend_, tmp_geometry_config, &tmp_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("static_point_mesh_initialize(%s) - renderer_frontend_static_point_mesh_import_or_acquire failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Output.
    *out_mesh_ = tmp_mesh;

    static_point_geometry_import_config_destroy(&tmp_geometry_config);
    point_vertices_destroy(&tmp_vertices);

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }

    static_point_geometry_import_config_destroy(&tmp_geometry_config);
    point_vertices_destroy(&tmp_vertices);

    return ret;
}

// AI(ChatGPT) Generated
// Sceneが保持する可変長点群を毎Frame Dynamic VBOへ転送する。
// 2つのMeshをImportしてからDrawすることで、
// 可変Vertex Countと非ゼロのDraw Range Firstを確認する。
static scene_result_t dynamic_point_draw(const test_scene_t* test_scene_, renderer_frontend_t* renderer_frontend_) {
    // AI(ChatGPT) Generated
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    dynamic_point_mesh_t meshes[DYNAMIC_POINT_MESH_COUNT] = { 0 };
    mat4x4f_t model_matrix = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(test_scene_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);

    // Dynamic VBO Reset.
    ret_renderer_frontend = renderer_frontend_dynamic_point_mesh_vbo_reset(renderer_frontend_);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("dynamic_point_draw(%s) - Dynamic Point VBO reset failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Create Meshes.
    for(size_t i = 0; i < DYNAMIC_POINT_MESH_COUNT; ++i) {
        ret_renderer_frontend = renderer_frontend_dynamic_point_mesh_create_from_vertices(
            renderer_frontend_,
            test_scene_->dynamic_point_vertices[i],
            test_scene_->dynamic_point_counts[i],
            &meshes[i],
            NULL);

        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
            ERROR_MESSAGE("dynamic_point_draw(%s) - Dynamic Point Mesh creation failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    // Draw.
    mat4f_identity(&model_matrix);

    for(size_t i = 0; i < DYNAMIC_POINT_MESH_COUNT; ++i) {
        ret_renderer_frontend = renderer_frontend_dynamic_point_mesh_draw(
            renderer_frontend_,
            &meshes[i],
            &model_matrix);

        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
            ERROR_MESSAGE("dynamic_point_draw(%s) - Dynamic Point Mesh draw failed.", scene_result_to_str(ret));
            goto cleanup;
        }
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

// AI(ChatGPT) Generated
// 模擬LiDARの点群をScene所有の固定長配列に生成する。
// 水平角・垂直角・距離から3次元座標を算出し、
// Frameごとに点数と模擬反射強度（色）を変化させる。
// 実際に使用するVertex数だけを更新し、残りの領域は使用しない。
static void dynamic_point_vertices_update(test_scene_t* test_scene_) {
    // AI(ChatGPT) Generated
    const size_t frame = test_scene_->dynamic_point_frame_index;

    for(size_t mesh_index = 0; mesh_index < DYNAMIC_POINT_MESH_COUNT; ++mesh_index) {
        const size_t point_count = DYNAMIC_POINT_MIN_COUNT
            + (frame * 17 + mesh_index * 211) % DYNAMIC_POINT_COUNT_PERIOD;

        const float azimuth_center = (0 == mesh_index) ? -0.23f : 0.23f;

        for(size_t i = 0; i < point_count; ++i) {
            // 点数に応じて512本の候補Beamから均等にサンプリングする。
            const size_t beam = i * DYNAMIC_POINT_CAPACITY / point_count;
            const size_t column = beam % DYNAMIC_POINT_COLUMNS;
            const size_t row = beam / DYNAMIC_POINT_COLUMNS;

            // 水平角・垂直角。
            const float azimuth = azimuth_center
                + ((float)column / (float)(DYNAMIC_POINT_COLUMNS - 1) - 0.5f) * 0.36f;

            const float elevation =
                ((float)row / (float)(DYNAMIC_POINT_ROWS - 1) - 0.5f) * 0.24f;

            // 模擬計測距離。
            const float distance = 6.0f + 0.5f * sinf(
                test_scene_->dynamic_point_phase
                + azimuth * 8.0f
                + elevation * 4.0f);

            const float horizontal_distance = distance * cosf(elevation);

            // 模擬反射強度。
            const uint8_t intensity = (uint8_t)(
                64 + (frame + beam * 13 + mesh_index * 53) % 192);

            point_vertex_t* vertex =
                &test_scene_->dynamic_point_vertices[mesh_index][i];

            // 球面座標から直交座標へ変換する。
            vertex->position = vec3f_initialize(
                horizontal_distance * sinf(azimuth),
                distance * sinf(elevation),
                -horizontal_distance * cosf(azimuth));

            vertex->color = (0 == mesh_index)
                ? vec4u8_initialize(intensity, (uint8_t)(intensity / 2), 0, 255)
                : vec4u8_initialize(0, (uint8_t)(intensity / 2), intensity, 255);
        }

        test_scene_->dynamic_point_counts[mesh_index] = point_count;
    }
}

static scene_result_t ui_text_draw(const test_scene_t* test_scene_, renderer_frontend_t* renderer_frontend_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    dynamic_ui_text_mesh_t tmp_12x24_mesh = { 0 };

    char frame_time_text[64];
    int written = 0;
    vec2f_t positions_12x24[1];
    mat4x4f_t model_matrix = { 0 };
    const char* texts[1];

    IF_ARG_NULL_GOTO_CLEANUP(test_scene_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);

    renderer_frontend_blend_set(renderer_frontend_, true);

    ret_renderer_frontend = renderer_frontend_dynamic_ui_text_mesh_vbo_reset(renderer_frontend_);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("ui_text_draw(%s) - renderer_frontend_dynamic_ui_text_mesh_vbo_reset failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    if(0.0f < test_scene_->delta_time) {
        written = snprintf(frame_time_text, sizeof(frame_time_text), "Frame: %.2f ms (%.1f FPS)", (double)test_scene_->delta_time * 1000.0, 1.0 / (double)test_scene_->delta_time);
    } else {
        written = snprintf(frame_time_text, sizeof(frame_time_text), "Frame: -- ms (-- FPS)");
    }
    if(written < 0 || (size_t)written >= sizeof(frame_time_text)) {
        ret = SCENE_RUNTIME_ERROR;
        ERROR_MESSAGE("ui_text_draw(%s) - Failed to format frame time.", scene_result_to_str(ret));
        goto cleanup;
    }
    texts[0] = frame_time_text;
    positions_12x24[0] = vec2f_initialize(20.0f, 60.0f);
    ret_renderer_frontend = renderer_frontend_dynamic_ui_text_mesh_import(renderer_frontend_, test_scene_->font_id_12x24, 1, texts, positions_12x24, vec4u8_initialize(255, 0, 0, 255), &tmp_12x24_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("ui_text_draw(%s) - renderer_frontend_dynamic_ui_text_mesh_import failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_ui_text_mesh_render_update(renderer_frontend_, &test_scene_->text_view_matrix, &test_scene_->text_projection_matrix);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("ui_text_draw(%s) - renderer_frontend_ui_text_mesh_render_update failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    mat4f_identity(&model_matrix);
    ret_renderer_frontend = renderer_frontend_dynamic_ui_text_mesh_draw(renderer_frontend_, &tmp_12x24_mesh, &model_matrix);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("ui_text_draw(%s) - renderer_frontend_dynamic_ui_text_mesh_draw failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_static_ui_text_mesh_draw(renderer_frontend_, &test_scene_->text_8x16_mesh, &model_matrix);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("ui_text_draw(%s) - renderer_frontend_static_ui_text_mesh_draw failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

static scene_result_t cube_mesh_initialize(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, textured_mesh_t* out_mesh_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    textured_geometry_import_config_t* tmp_geometry_config = NULL;
    phong_material_import_config_t* tmp_material_config = NULL;
    texture_import_config_t* tmp_diffuse_texture_config = NULL;
    texture_import_config_t* tmp_specular_texture_config = NULL;
    texture_import_config_t* tmp_normal_texture_config = NULL;

    textured_mesh_t tmp_mesh = { 0 };
    static const textured_vertex_t vertices[] = {
        // +Z
        // position,    normal,        tex_coord, tangent
        { {{-1,-1, 1}}, {{0,0,127,0}}, {{0,0}},   {{127,0,0,127}} },
        { {{ 1,-1, 1}}, {{0,0,127,0}}, {{1,0}},   {{127,0,0,127}} },
        { {{ 1, 1, 1}}, {{0,0,127,0}}, {{1,1}},   {{127,0,0,127}} },
        { {{-1, 1, 1}}, {{0,0,127,0}}, {{0,1}},   {{127,0,0,127}} },

        // -Z
        { {{ 1,-1,-1}}, {{0,0,-127,0}}, {{0,0}}, {{-127,0,0,127}} },
        { {{-1,-1,-1}}, {{0,0,-127,0}}, {{1,0}}, {{-127,0,0,127}} },
        { {{-1, 1,-1}}, {{0,0,-127,0}}, {{1,1}}, {{-127,0,0,127}} },
        { {{ 1, 1,-1}}, {{0,0,-127,0}}, {{0,1}}, {{-127,0,0,127}} },

        // +X
        { {{1,-1, 1}}, {{127,0,0,0}}, {{0,0}}, {{0,0,-127,127}} },
        { {{1,-1,-1}}, {{127,0,0,0}}, {{1,0}}, {{0,0,-127,127}} },
        { {{1, 1,-1}}, {{127,0,0,0}}, {{1,1}}, {{0,0,-127,127}} },
        { {{1, 1, 1}}, {{127,0,0,0}}, {{0,1}}, {{0,0,-127,127}} },

        // -X
        { {{-1,-1,-1}}, {{-127,0,0,0}}, {{0,0}}, {{0,0,127,127}} },
        { {{-1,-1, 1}}, {{-127,0,0,0}}, {{1,0}}, {{0,0,127,127}} },
        { {{-1, 1, 1}}, {{-127,0,0,0}}, {{1,1}}, {{0,0,127,127}} },
        { {{-1, 1,-1}}, {{-127,0,0,0}}, {{0,1}}, {{0,0,127,127}} },

        // +Y
        { {{-1,1, 1}}, {{0,127,0,0}}, {{0,0}}, {{127,0,0,127}} },
        { {{ 1,1, 1}}, {{0,127,0,0}}, {{1,0}}, {{127,0,0,127}} },
        { {{ 1,1,-1}}, {{0,127,0,0}}, {{1,1}}, {{127,0,0,127}} },
        { {{-1,1,-1}}, {{0,127,0,0}}, {{0,1}}, {{127,0,0,127}} },

        // -Y
        { {{-1,-1,-1}}, {{0,-127,0,0}}, {{0,0}}, {{127,0,0,127}} },
        { {{ 1,-1,-1}}, {{0,-127,0,0}}, {{1,0}}, {{127,0,0,127}} },
        { {{ 1,-1, 1}}, {{0,-127,0,0}}, {{1,1}}, {{127,0,0,127}} },
        { {{-1,-1, 1}}, {{0,-127,0,0}}, {{0,1}}, {{127,0,0,127}} },
    };
    static const uint32_t indices[] = {
        0,  1,  2,  0,  2,  3,
        4,  5,  6,  4,  6,  7,
        8,  9, 10,  8, 10, 11,
        12, 13, 14, 12, 14, 15,
        16, 17, 18, 16, 18, 19,
        20, 21, 22, 20, 22, 23,
    };
    const phong_material_t material = {
        .ambient = {{0.15f, 0.15f, 0.15f}},
        .diffuse = {{0.4f, 0.4f, 0.4f}},
        .specular = {{1.0f, 1.0f, 1.0f}},
        .shininess = 8.0f,
    };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, SCENE_INVALID_ARGUMENT);

    ret_resource_pipeline = textured_geometry_import_config_create_for_vertex_import(
        "test_cube",
        vertices,
        sizeof(vertices) / sizeof(vertices[0]),
        indices,
        sizeof(indices) / sizeof(indices[0]),
        false,
        &tmp_geometry_config);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("cube_mesh_initialize(%s) - textured_geometry_import_config_create_for_vertex_import failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = phong_material_import_config_create_for_material_import(
        "test_cube_material",
        &material,
        &tmp_material_config);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("cube_mesh_initialize(%s) - phong_material_import_config_create_for_material_import failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Texture Import Config.
    ret_resource_pipeline = texture_import_config_create_for_file_import(
        "test_panel_diffuse",
        asset_root_path_,
        "test_scene/textures",
        "test_panel_diffuse",
        "bmp",
        &tmp_diffuse_texture_config);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("cube_mesh_initialize(%s) - Texture import config creation failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = texture_import_config_create_for_file_import(
        "test_panel_specular",
        asset_root_path_,
        "test_scene/textures",
        "test_panel_specular",
        "bmp",
        &tmp_specular_texture_config);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("cube_mesh_initialize(%s) - Texture import config creation failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = texture_import_config_create_for_file_import(
        "test_panel_normal",
        asset_root_path_,
        "test_scene/textures",
        "test_panel_normal",
        "bmp",
        &tmp_normal_texture_config);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = scene_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("cube_mesh_initialize(%s) - Texture import config creation failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_frontend = renderer_frontend_textured_mesh_import_or_acquire(
        renderer_frontend_,
        tmp_geometry_config,
        tmp_material_config,
        tmp_diffuse_texture_config,
        tmp_specular_texture_config,
        tmp_normal_texture_config,
        &tmp_mesh);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = scene_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("cube_mesh_initialize(%s) - renderer_frontend_textured_mesh_import_or_acquire failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    phong_material_import_config_destroy(&tmp_material_config);
    textured_geometry_import_config_destroy(&tmp_geometry_config);
    texture_import_config_destroy(&tmp_diffuse_texture_config);
    texture_import_config_destroy(&tmp_specular_texture_config);
    texture_import_config_destroy(&tmp_normal_texture_config);

    *out_mesh_ = tmp_mesh;

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }
    phong_material_import_config_destroy(&tmp_material_config);
    textured_geometry_import_config_destroy(&tmp_geometry_config);
    texture_import_config_destroy(&tmp_diffuse_texture_config);
    texture_import_config_destroy(&tmp_specular_texture_config);
    texture_import_config_destroy(&tmp_normal_texture_config);
    return ret;
}

static scene_result_t test_scene_camera_create(const flight_camera_key_bind_t* camera_key_binds_, int framebuffer_width_, int framebuffer_height_, mat4x4f_t* out_view_matrix_, mat4x4f_t* out_projection_matrix_, flight_camera_t** out_flight_camera_) {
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
        ERROR_MESSAGE("test_scene_camera_create(%s) - Provided framebuffer_width_ or framebuffer_height_ is not valid.", scene_result_to_str(ret));
        goto cleanup;
    }

    aspect = (float)framebuffer_width_ / (float)framebuffer_height_;
    ret_camera = flight_camera_create(camera_key_binds_, s_default_fovy_degrees, aspect, s_default_near_clip, s_default_far_clip, &tmp_flight_camera);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("test_scene_camera_create(%s) - flight_camera_create failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_camera = flight_camera_view_matrix_get(tmp_flight_camera, &tmp_view_matrix);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("test_scene_camera_create(%s) - flight_camera_view_matrix_get failed.", scene_result_to_str(ret));
        goto cleanup;
    }
    ret_camera = flight_camera_perspective_matrix_get(tmp_flight_camera, &tmp_projection_matrix);
    if(CAMERA_SUCCESS != ret_camera) {
        ret = scene_result_convert_camera(ret_camera);
        ERROR_MESSAGE("test_scene_camera_create(%s) - flight_camera_perspective_matrix_get failed.", scene_result_to_str(ret));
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

static scene_result_t render_packet_build(const test_scene_t* test_scene_, render_packet_t* packet_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    render_packet_result_t ret_render_packet = RENDER_PACKET_INVALID_ARGUMENT;

    const size_t point_mesh_count = 1;

    IF_ARG_NULL_GOTO_CLEANUP(test_scene_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(packet_, ret, SCENE_INVALID_ARGUMENT);

    render_packet_deinitialize(packet_);
    ret_render_packet = render_packet_initialize(0, point_mesh_count, 6, 0, 1, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_initialize failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_point_mesh_push(&test_scene_->point_mesh, &test_scene_->point_mesh_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_point_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_ui_mesh_push(&test_scene_->large_icon_ui_mesh, &test_scene_->large_icon_ui_mesh_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_ui_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_ui_mesh_push(&test_scene_->small_icon_ui_mesh, &test_scene_->small_icon_ui_mesh_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_ui_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_ui_mesh_push(&test_scene_->solid_color_ui_mesh_large, &test_scene_->solid_color_ui_mesh_large_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_ui_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_ui_mesh_push(&test_scene_->solid_color_ui_mesh_small, &test_scene_->solid_color_ui_mesh_small_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_ui_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_ui_mesh_push(&test_scene_->builtin_ui_mesh_large, &test_scene_->builtin_ui_mesh_large_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_ui_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_ui_mesh_push(&test_scene_->builtin_ui_mesh_small, &test_scene_->builtin_ui_mesh_small_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_ui_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret_render_packet = render_packet_textured_mesh_push(&test_scene_->cube_mesh, &test_scene_->cube_model_matrix, packet_);
    if(RENDER_PACKET_SUCCESS != ret_render_packet) {
        ret = scene_result_convert_render_packet(ret_render_packet);
        ERROR_MESSAGE("render_packet_build(%s) - render_packet_textured_mesh_push failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    ret = SCENE_SUCCESS;

cleanup:
    return ret;
}

// テスト用頂点データ生成処理(Chat GPT Generated)
static scene_result_t point_vertices_create(point_vertex_t** out_vertices_, size_t* out_vertex_count_) {
    scene_result_t ret = SCENE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    enum { POINTS_PER_AXIS = 9 };

    const size_t vertex_count = POINTS_PER_AXIS * POINTS_PER_AXIS * POINTS_PER_AXIS;
    const float spacing = 0.5f;
    const float center = (float)(POINTS_PER_AXIS - 1) * 0.5f;

    point_vertex_t* tmp_vertices = NULL;
    size_t vertex_index = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(out_vertices_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertex_count_, ret, SCENE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_vertices_, ret, SCENE_BAD_OPERATION);

    if(0 != *out_vertex_count_) {
        ret = SCENE_BAD_OPERATION;
        ERROR_MESSAGE("point_vertices_create(%s) - Output vertex count is not zero.", scene_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    ret_general_allocator = general_allocator_allocate(
        sizeof(*tmp_vertices) * vertex_count,
        GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY,
        (void**)&tmp_vertices);

    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = scene_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("point_vertices_create(%s) - general_allocator_allocate failed.", scene_result_to_str(ret));
        goto cleanup;
    }

    for(size_t z = 0; z < POINTS_PER_AXIS; ++z) {
        for(size_t y = 0; y < POINTS_PER_AXIS; ++y) {
            for(size_t x = 0; x < POINTS_PER_AXIS; ++x) {
                point_vertex_t* vertex = &tmp_vertices[vertex_index];

                vertex->position = vec3f_initialize(
                    ((float)x - center) * spacing,
                    ((float)y - center) * spacing,
                    ((float)z - center) * spacing);

                vertex->color = vec4u8_initialize(
                    (uint8_t)(x * 255 / (POINTS_PER_AXIS - 1)),
                    (uint8_t)(y * 255 / (POINTS_PER_AXIS - 1)),
                    (uint8_t)(z * 255 / (POINTS_PER_AXIS - 1)),
                    255);

                ++vertex_index;
            }
        }
    }

    // Commit.
    *out_vertices_ = tmp_vertices;
    *out_vertex_count_ = vertex_count;
    tmp_vertices = NULL;

    ret = SCENE_SUCCESS;

cleanup:
    if(SCENE_DATA_CORRUPTED == ret || SCENE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_vertices) {
        general_allocator_free((void**)&tmp_vertices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    return ret;
}

static void point_vertices_destroy(point_vertex_t** vertices_) {
    if(NULL == vertices_ || NULL == *vertices_) {
        return;
    }
    general_allocator_free((void**)vertices_, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
}
