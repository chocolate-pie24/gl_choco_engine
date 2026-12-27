// SPDX-License-Identifier: MIT
// Copyright (c) 2025 chocolate-pie24

/** @ingroup application
 *
 * @file application.c
 * @author chocolate-pie24
 * @brief プロジェクトの最上位レイヤーで全サブシステムのオーケストレーションを行うAPIの実装
 *
 * @date 2025-09-20
 *
 */
#include "application/application.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include <time.h>   // for nanosleep TODO: remove this!!

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"
#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/core/event/keyboard_event.h"

#include "engine/io_utils/fs_path.h"

#include "engine/camera/flight_camera.h"

// Platform System
#include "engine/systems/platform_system/core/platform_system_types.h"
#include "engine/systems/platform_system/config/platform_system_config.h"
#include "engine/systems/platform_system/platform_system.h"

// Renderer System
#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"
#include "engine/systems/renderer/renderer_frontend/renderer_frontend.h"

// Application Layer
#include "application/core/application_types.h"
#include "application/core/application_err_utils.h"

#include "application/event/application_frame_state.h"
#include "application/diagnostics/application_diagnostics.h"

// Demos
#include "application/scenes/scene_concretes/demos/sample_robot/sample_robot.h"
#include "application/scenes/scene_concretes/demos/test_scene/test_scene.h"
#include "application/scenes/scene_concretes/demos/brokenstoneslab/brokenstoneslab.h"
#include "application/scenes/core/scene_types.h"
#include "application/scenes/scene_context.h"

/**
 * @brief アプリケーション内部状態とエンジン各サブシステム状態管理構造体インスタンスを保持する
 *
 */
typedef struct application_state {
    // SubSystem Configuration
    platform_system_config_t platform_system_config;
    renderer_frontend_config_t renderer_frontend_config;

    // Application Input Configurations.
    application_diagnostics_config_t diag_config;
    sample_robot_scene_config_t sample_robot_scene_config;
    test_scene_config_t test_scene_config;
    brokenstoneslab_config_t brokenstoneslab_config;

    // Scene Selection Keybinds.
    keycode_t sample_robot_scene_keybind;
    keycode_t stl_viewer_scene_keybind;
    keycode_t test_scene_keybind;
    keycode_t brokenstoneslab_keybind;

    // application status
    bool window_should_close;   /**< ウィンドウクローズ指示フラグ */

    // ファイルパス
    fs_path_t* executable_directory;
    fs_path_t* asset_root_path;

    // Subsystem Allocator
    subsystem_allocator_t* subsystem_allocator;

    // Platform System
    platform_system_t* platform_system;
    const platform_event_view_t* platform_event_view;

    // Renderer System
    renderer_frontend_t* renderer_frontend;

    // Frame State
    application_frame_state_t frame_state;

    // Demo scenes
    scene_context_t* scene_context;
} application_state_t;

static application_state_t* s_application_state = NULL; /**< アプリケーション内部状態およびエンジン各サブシステム内部状態 */

// Frame Orchestration.
static application_result_t application_events_update(void);
static application_result_t scene_selection_update(void);

// Subsystem Configurations.
static void platform_system_config_initialize(platform_system_config_t* config_);
static void renderer_frontend_config_initialize(renderer_frontend_config_t* config_);

// Application Input Configuration.
static application_result_t keybinds_initialize(application_state_t* state_);

// Application Resource Setup.
static application_result_t directory_path_initialize(fs_path_t** out_executable_directory_, fs_path_t** out_asset_root_path_);

application_result_t application_create(void) {
    application_result_t ret = APPLICATION_RUNTIME_ERROR;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    platform_system_result_t ret_platform_system = PLATFORM_SYSTEM_INVALID_ARGUMENT;
    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;
    scene_result_t ret_scene = SCENE_INVALID_ARGUMENT;

    application_state_t* tmp_state = NULL;
    subsystem_allocator_t* tmp_subsystem_allocator = NULL;
    platform_system_t* tmp_platform_system = NULL;
    renderer_frontend_t* tmp_renderer_frontend = NULL;
    fs_path_t* tmp_executable_directory = NULL;
    fs_path_t* tmp_asset_root_path = NULL;
    scene_context_t* tmp_scene_context = NULL;

    size_t subsystem_memory_pool_size = 0;

    // Preconditions
    if(NULL != s_application_state) {
        ERROR_MESSAGE("application_create(%s) - Application state is already initialized.", application_result_to_str(APPLICATION_RUNTIME_ERROR));
        ret = APPLICATION_RUNTIME_ERROR;
        goto cleanup;
    }

    // Prepare.
    // Application Infrastructure.
    //   Application State
    //   Subsystem Allocator
    //   Directory Paths
    INFO_MESSAGE("Creating application infrastructure...");
    ret_general_allocator = general_allocator_allocate(sizeof(*tmp_state), GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION, (void**)&tmp_state);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = application_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("application_create(%s) - Failed to allocate memory for application state.", application_result_to_str(ret));
        goto cleanup;
    }

    subsystem_memory_pool_size = 128 * KIB;
    ret_subsystem_allocator = subsystem_allocator_create(subsystem_memory_pool_size, &tmp_subsystem_allocator);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = application_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("application_create(%s) - Failed to allocate memory for subsystem allocator.", application_result_to_str(ret));
        goto cleanup;
    }

    ret = directory_path_initialize(&tmp_executable_directory, &tmp_asset_root_path);
    if(APPLICATION_SUCCESS != ret) {
        ERROR_MESSAGE("application_create(%s) - directory_path_initialize failed.", application_result_to_str(ret));
        goto cleanup;
    }
    INFO_MESSAGE("Application infrastructure created successfully.");

    // Platform System.
    INFO_MESSAGE("Creating platform system...");
    platform_system_config_initialize(&tmp_state->platform_system_config);

    ret_platform_system = platform_system_create(&tmp_state->platform_system_config, tmp_subsystem_allocator, &tmp_state->frame_state.framebuffer_width, &tmp_state->frame_state.framebuffer_height, &tmp_platform_system);
    if(PLATFORM_SYSTEM_SUCCESS != ret_platform_system) {
        ret = application_result_convert_platform_system(ret_platform_system);
        ERROR_MESSAGE("application_create(%s) - platform_system_create failed.", application_result_to_str(ret));
        goto cleanup;
    }
    INFO_MESSAGE("Platform system created successfully.");

    // Renderer System.
    INFO_MESSAGE("Creating renderer frontend...");
    renderer_frontend_config_initialize(&tmp_state->renderer_frontend_config);
    ret_renderer_frontend = renderer_frontend_create(&tmp_state->renderer_frontend_config, tmp_subsystem_allocator, fs_path_fullpath_get(tmp_executable_directory), "../../assets/shaders/", &tmp_renderer_frontend);
    if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
        ret = application_result_convert_renderer_frontend(ret_renderer_frontend);
        ERROR_MESSAGE("application_create(%s) - renderer_frontend_create failed.", application_result_to_str(ret));
        goto cleanup;
    }
    INFO_MESSAGE("Renderer frontend created successfully.");

    // Scene.
    INFO_MESSAGE("Creating scene...");
    ret_scene = scene_context_create(&tmp_scene_context);
    if(SCENE_SUCCESS != ret_scene) {
        ret = application_result_convert_scene(ret_scene);
        ERROR_MESSAGE("application_create(%s) - scene_context_create failed.", application_result_to_str(ret));
        goto cleanup;
    }
    INFO_MESSAGE("Scene context created successfully.");

    // Keybinds.
    ret = keybinds_initialize(tmp_state);
    if(APPLICATION_SUCCESS != ret) {
        ERROR_MESSAGE("application_create(%s) - keybinds_initialize failed.", application_result_to_str(ret));
        goto cleanup;
    }

    ret = application_diagnostics_runtime_status_report(tmp_subsystem_allocator, tmp_renderer_frontend);
    if(APPLICATION_SUCCESS != ret) {
        ERROR_MESSAGE("application_create(%s) - application_diagnostics_runtime_status_report failed.", application_result_to_str(ret));
        goto cleanup;
    }

    // Commit.
    tmp_state->platform_system = tmp_platform_system;
    tmp_state->subsystem_allocator = tmp_subsystem_allocator;
    tmp_state->renderer_frontend = tmp_renderer_frontend;
    tmp_state->asset_root_path = tmp_asset_root_path;
    tmp_state->executable_directory = tmp_executable_directory;
    tmp_state->scene_context = tmp_scene_context;

    s_application_state = tmp_state;
    tmp_state = NULL;
    tmp_subsystem_allocator = NULL;
    tmp_platform_system = NULL;
    tmp_renderer_frontend = NULL;
    tmp_executable_directory = NULL;
    tmp_asset_root_path = NULL;
    tmp_scene_context = NULL;
    INFO_MESSAGE("Application created successfully.");

    ret = APPLICATION_SUCCESS;

cleanup:
    if(APPLICATION_DATA_CORRUPTED == ret || APPLICATION_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_scene_context && NULL != tmp_renderer_frontend) {
        scene_context_destroy(tmp_renderer_frontend, &tmp_scene_context);
    }
    if(NULL != tmp_renderer_frontend) {
        renderer_frontend_deinitialize(tmp_renderer_frontend);
    }
    if(NULL != tmp_platform_system) {
        platform_system_deinitialize(tmp_platform_system);
    }
    if(NULL != tmp_executable_directory) {
        fs_path_destroy(&tmp_executable_directory);
    }
    if(NULL != tmp_asset_root_path) {
        fs_path_destroy(&tmp_asset_root_path);
    }
    if(NULL != tmp_subsystem_allocator) {
        subsystem_allocator_destroy(&tmp_subsystem_allocator);
    }
    if(NULL != tmp_state) {
        general_allocator_free((void**)&tmp_state, GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION);
    }

    return ret;
}

// TODO: 全subsystem終了後、general allocatorのstatusを表示しても良い
void application_destroy(void) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    INFO_MESSAGE("Starting application shutdown...");
    if(NULL == s_application_state) {
        goto cleanup;
    }

    if(NULL != s_application_state->scene_context) {
        scene_context_destroy(s_application_state->renderer_frontend, &s_application_state->scene_context);
    }
    if(NULL != s_application_state->renderer_frontend) {
        renderer_frontend_deinitialize(s_application_state->renderer_frontend);
    }
    if(NULL != s_application_state->platform_system) {
        platform_system_deinitialize(s_application_state->platform_system);
    }
    if(NULL != s_application_state->executable_directory) {
        fs_path_destroy(&s_application_state->executable_directory);
    }
    if(NULL != s_application_state->asset_root_path) {
        fs_path_destroy(&s_application_state->asset_root_path);
    }

    ret = application_diagnostics_cpu_memory_status_report(s_application_state->subsystem_allocator);
    if(APPLICATION_SUCCESS != ret) {
        ERROR_MESSAGE("application_destroy(%s) - application_diagnostics_cpu_memory_status_report failed.", application_result_to_str(ret));
        if(APPLICATION_DATA_CORRUPTED == ret) {
            goto cleanup;
        }
    }

    subsystem_allocator_destroy(&s_application_state->subsystem_allocator);
    general_allocator_free((void**)&s_application_state, GENERAL_ALLOCATOR_MEMORY_TAG_APPLICATION);

    INFO_MESSAGE("Application destroyed successfully.");
cleanup:
    return;
}

application_result_t application_run(void) {
    application_result_t ret = APPLICATION_SUCCESS;

    scene_result_t ret_scene = SCENE_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    struct timespec frame_start_prev = { 0 };
    struct timespec frame_start_current = { 0 };

    bool frame_start_prev_valid = false;
    float delta_time = 0.0f;

    const int64_t target_frame_time_ns = 1000000000LL / 60;

    struct timespec frame_end = { 0 };
    struct timespec sleep_time = { 0 };

    int64_t elapsed_time_ns = 0;
    int64_t remaining_time_ns = 0;

    if(NULL == s_application_state) {
        ret = APPLICATION_RUNTIME_ERROR;
        ERROR_MESSAGE("application_run(%s) - Application is not initialized.", application_result_to_str(ret));
        goto cleanup;
    }

    // Scene選択ガイド
    INFO_MESSAGE("Scene selection: Press 3 for Sample Robot, 4 for STL Viewer, 5 for Test Scene.");

    // TODO: window NULLチェック
    while(!s_application_state->window_should_close) {
        if(0 != clock_gettime(CLOCK_MONOTONIC, &frame_start_current)) {
            ret = APPLICATION_RUNTIME_ERROR;
            ERROR_MESSAGE("application_run(%s) - clock_gettime failed.", application_result_to_str(ret));
            goto cleanup;
        }
        if(frame_start_prev_valid) {
            delta_time = (float)((double)(frame_start_current.tv_sec - frame_start_prev.tv_sec) + (double)(frame_start_current.tv_nsec - frame_start_prev.tv_nsec) / 1000000000.0);
        }
        frame_start_prev = frame_start_current;
        frame_start_prev_valid = true;

        application_frame_state_begin_frame(&s_application_state->frame_state);

        // Application State Update.
        ret = application_events_update();
        if(APPLICATION_SUCCESS != ret) {
            ERROR_MESSAGE("application_run(%s) - application_events_update failed.", application_result_to_str(ret));
            goto cleanup;
        }

        // Scene Selection Update.
        ret = scene_selection_update();
        if(APPLICATION_SUCCESS != ret) {
            ERROR_MESSAGE("application_run(%s) - scene_selection_update failed.", application_result_to_str(ret));
            goto cleanup;
        }

        // Diagnostics Update.
        ret = application_diagnostics_update(&s_application_state->diag_config, s_application_state->platform_event_view, &s_application_state->frame_state);
        if(APPLICATION_SUCCESS != ret) {
            ERROR_MESSAGE("application_run(%s) - application_diagnostics_update failed.", application_result_to_str(ret));
            goto cleanup;
        }

        // Diagnostics.
        if(s_application_state->frame_state.runtime_status_report_requested) {
            ret = application_diagnostics_runtime_status_report(s_application_state->subsystem_allocator, s_application_state->renderer_frontend);
            if(APPLICATION_SUCCESS != ret) {
                ERROR_MESSAGE("application_run(%s) - application_diagnostics_runtime_status_report failed.", application_result_to_str(ret));
                goto cleanup;
            }
        } else if(s_application_state->frame_state.validation_report_requested) {
            WARN_MESSAGE("application_run - not impremented yet...");
        }

        // Scene Update.
        ret_scene = scene_context_update(s_application_state->scene_context, s_application_state->platform_event_view, delta_time, s_application_state->frame_state.window_resized, s_application_state->frame_state.framebuffer_width, s_application_state->frame_state.framebuffer_height);
        if(SCENE_SUCCESS != ret_scene) {
            ret = application_result_convert_scene(ret_scene);
            ERROR_MESSAGE("application_run(%s) - scene_context_update failed.", application_result_to_str(ret));
            goto cleanup;
        }

        // Render Frame.
        //   Framebuffer setup
        //   Render Packet build
        //   Render Packet execution
        //   Buffer swap
        renderer_frontend_framebuffer_clear(s_application_state->renderer_frontend, RENDERER_CLEAR_COLOR_BIT | RENDERER_CLEAR_DEPTH_BIT);
        renderer_frontend_depth_test_set(s_application_state->renderer_frontend, true);
        renderer_frontend_blend_set(s_application_state->renderer_frontend, false); // 各種描画で必要な段階でscene側でtrueにする
        ret_renderer_frontend = renderer_frontend_viewport_set(s_application_state->renderer_frontend, 0, 0, s_application_state->frame_state.framebuffer_width, s_application_state->frame_state.framebuffer_height);
        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = application_result_convert_renderer_frontend(ret_renderer_frontend);
            ERROR_MESSAGE("application_run(%s) - renderer_frontend_viewport_set failed.", application_result_to_str(ret));
            goto cleanup;
        }

        ret_scene = scene_context_draw(s_application_state->scene_context, s_application_state->renderer_frontend);
        if(SCENE_SUCCESS != ret_scene) {
            ret = application_result_convert_scene(ret_scene);
            ERROR_MESSAGE("application_run(%s) - scene_context_draw failed.", application_result_to_str(ret));
            goto cleanup;
        }

        platform_system_swap_buffers(s_application_state->platform_system);

        if(0 != clock_gettime(CLOCK_MONOTONIC, &frame_end)) {
            ret = APPLICATION_RUNTIME_ERROR;
            ERROR_MESSAGE("application_run(%s) - clock_gettime failed.", application_result_to_str(ret));
            goto cleanup;
        }
        elapsed_time_ns = (int64_t)(frame_end.tv_sec - frame_start_current.tv_sec) * 1000000000LL + (int64_t)(frame_end.tv_nsec - frame_start_current.tv_nsec);
        remaining_time_ns = target_frame_time_ns - elapsed_time_ns;
        if(0 < remaining_time_ns) {
            sleep_time.tv_sec = 0;
            sleep_time.tv_nsec = (long)remaining_time_ns;

            nanosleep(&sleep_time, NULL);
        }
    }
cleanup:
    return ret;
}

/*
 * Event Integration Policy
 *
 * Platform SystemはPlatform由来のイベントを取得・提供する。
 * 複数のイベントソースを統合する責務はApplicationが持つ。
 *
 * 現在はPlatformのみがイベントソースであるため、
 * platform_event_view_tをコピーせず、そのまま借用して利用する。
 *
 * 将来、通信や他のSubsystem等からイベントを取得する場合は、
 * このApplicationのイベント更新処理で各ソースの情報を収集し、
 * Application側のhelper等で必要な統合を行う。
 *
 * 統合時のイベント形式、順序、競合処理、Storage、Lifetimeは
 * 追加されるイベントソースの性質とApplicationの要求に基づいて決定する。
 *
 * Engine / Platform Systemにはイベント統合の責務を持たせない。
 */
static application_result_t application_events_update(void) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    platform_system_result_t ret_platform_system = PLATFORM_SYSTEM_INVALID_ARGUMENT;

    if(NULL == s_application_state) {
        ret = APPLICATION_BAD_OPERATION;
        ERROR_MESSAGE("application_events_update(%s) - Application state is not initialized.", application_result_to_str(ret));
        goto cleanup;
    }

    ret_platform_system = platform_system_update(s_application_state->platform_system, &s_application_state->platform_event_view);
    if(PLATFORM_SYSTEM_SUCCESS != ret_platform_system) {
        ret = application_result_convert_platform_system(ret_platform_system);
        ERROR_MESSAGE("application_events_update(%s) - platform_system_update failed.", application_result_to_str(ret));
        goto cleanup;
    }
    s_application_state->window_should_close = s_application_state->platform_event_view->window_close_requested;

    for(size_t i = 0; i != s_application_state->platform_event_view->window_event_count; ++i) {
        if(WINDOW_EVENT_RESIZE == s_application_state->platform_event_view->window_events[i].event_code) {
            s_application_state->frame_state.framebuffer_width = s_application_state->platform_event_view->window_events[i].event_args.framebuffer_width;
            s_application_state->frame_state.framebuffer_height = s_application_state->platform_event_view->window_events[i].event_args.framebuffer_height;
            s_application_state->frame_state.window_resized = true;
        }
    }

    ret = APPLICATION_SUCCESS;

cleanup:
    return ret;
}

static application_result_t scene_selection_update(void) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    scene_result_t ret_scene = SCENE_INVALID_ARGUMENT;

    if(NULL == s_application_state) {
        ret = APPLICATION_BAD_OPERATION;
        ERROR_MESSAGE("scene_selection_update(%s) - Application state is not initialized.", application_result_to_str(ret));
        goto cleanup;
    }
    if(NULL == s_application_state->platform_event_view) {
        ret = APPLICATION_DATA_CORRUPTED;
        ERROR_MESSAGE("scene_selection_update(%s) - Application state is corrupted.", application_result_to_str(ret));
        goto cleanup;
    }
    if(0 == s_application_state->frame_state.framebuffer_width || 0 == s_application_state->frame_state.framebuffer_height) {   // window最小化中はscene切り替えを行わない
        ret = APPLICATION_SUCCESS;
        goto cleanup;
    }

    for(size_t i = 0; i != s_application_state->platform_event_view->keyboard_event_count; ++i) {
        if(!s_application_state->platform_event_view->keyboard_events[i].event_args.pressed) {
            continue;
        }

        if(s_application_state->platform_event_view->keyboard_events[i].key == s_application_state->sample_robot_scene_keybind) {
            if(SCENE_SAMPLE_ROBOT != scene_context_current_scene_get(s_application_state->scene_context)) {
                INFO_MESSAGE("Switching to Sample Robot scene...");
                ret_scene = scene_context_change_scene(
                    s_application_state->scene_context,
                    s_application_state->renderer_frontend,
                    (const void*)&s_application_state->sample_robot_scene_config,
                    fs_path_fullpath_get(s_application_state->asset_root_path),
                    s_application_state->frame_state.framebuffer_width,
                    s_application_state->frame_state.framebuffer_height,
                    SCENE_SAMPLE_ROBOT);

                if(SCENE_SUCCESS != ret_scene) {
                    ret = application_result_convert_scene(ret_scene);
                    ERROR_MESSAGE("scene_selection_update(%s) - scene_context_change_scene failed.", application_result_to_str(ret));
                    goto cleanup;
                }
                INFO_MESSAGE("Switched to Sample Robot scene.");
            }
            break;
        } else if(s_application_state->platform_event_view->keyboard_events[i].key == s_application_state->stl_viewer_scene_keybind) {
            if(SCENE_STL_VIEWER != scene_context_current_scene_get(s_application_state->scene_context)) {
                INFO_MESSAGE("Switching to STL Viewer scene...");
                ret_scene = scene_context_change_scene(
                    s_application_state->scene_context,
                    s_application_state->renderer_frontend,
                    NULL,
                    fs_path_fullpath_get(s_application_state->asset_root_path),
                    s_application_state->frame_state.framebuffer_width,
                    s_application_state->frame_state.framebuffer_height,
                    SCENE_STL_VIEWER);

                if(SCENE_SUCCESS != ret_scene) {
                    ret = application_result_convert_scene(ret_scene);
                    ERROR_MESSAGE("scene_selection_update(%s) - scene_context_change_scene failed.", application_result_to_str(ret));
                    goto cleanup;
                }
                INFO_MESSAGE("Switched to STL Viewer scene.");
            }
            break;
        } else if(s_application_state->platform_event_view->keyboard_events[i].key == s_application_state->test_scene_keybind) {
            if(SCENE_TEST != scene_context_current_scene_get(s_application_state->scene_context)) {
                INFO_MESSAGE("Switching to Test scene...");
                ret_scene = scene_context_change_scene(
                    s_application_state->scene_context,
                    s_application_state->renderer_frontend,
                    (const void*)&s_application_state->test_scene_config,
                    fs_path_fullpath_get(s_application_state->asset_root_path),
                    s_application_state->frame_state.framebuffer_width,
                    s_application_state->frame_state.framebuffer_height,
                    SCENE_TEST);

                if(SCENE_SUCCESS != ret_scene) {
                    ret = application_result_convert_scene(ret_scene);
                    ERROR_MESSAGE("scene_selection_update(%s) - scene_context_change_scene failed.", application_result_to_str(ret));
                    goto cleanup;
                }
                INFO_MESSAGE("Switched to Test scene.");
            }
            break;
        } else if(s_application_state->platform_event_view->keyboard_events[i].key == s_application_state->brokenstoneslab_keybind) {
            if(SCENE_BROKENSTONESLAB != scene_context_current_scene_get(s_application_state->scene_context)) {
                INFO_MESSAGE("Switching to BrokenStoneSlab scene...");
                ret_scene = scene_context_change_scene(
                    s_application_state->scene_context,
                    s_application_state->renderer_frontend,
                    (const void*)&s_application_state->brokenstoneslab_config,
                    fs_path_fullpath_get(s_application_state->asset_root_path),
                    s_application_state->frame_state.framebuffer_width,
                    s_application_state->frame_state.framebuffer_height,
                    SCENE_BROKENSTONESLAB);

                if(SCENE_SUCCESS != ret_scene) {
                    ret = application_result_convert_scene(ret_scene);
                    ERROR_MESSAGE("scene_selection_update(%s) - scene_context_change_scene failed.", application_result_to_str(ret));
                    goto cleanup;
                }
                INFO_MESSAGE("Switched to BrokenStoneSlab scene.");
            }
            break;
        }
    }

    ret = APPLICATION_SUCCESS;

cleanup:
    return ret;
}

static void platform_system_config_initialize(platform_system_config_t* config_) {
    config_->window_height = 768;
    config_->window_width = 1024;
    config_->window_label = "test_window";
}

static void renderer_frontend_config_initialize(renderer_frontend_config_t* config_) {
    // Resource Registry
    config_->registry_config.max_line_geometry_count = 128;
    config_->registry_config.max_point_mesh_geometry_count = 1024;
    config_->registry_config.max_ui_geometry_count = 16;
    config_->registry_config.max_point_normal_geometry_count = 128;
    config_->registry_config.max_texture_count = 16;
    config_->registry_config.max_phong_material_count = 128;
    config_->registry_config.max_font_count = 8;
    config_->registry_config.max_textured_geometry_count = 16;

    // Line Mesh
    // デバッグ用の座標軸、境界線、ワイヤーフレーム等の描画に使用する。
    // line_capacityはVBOに同時に保持可能な総線分数を指定する。1線分につき2頂点を使用する。
    // VBO Size = line_capacity * 2 * sizeof(line_vertex_t)
    // max_allocation_countは同時に生存可能なGPU Allocation数の上限を指定する。
    config_->gpu_buffer_config.line_max_allocation_count = 512;
    config_->gpu_buffer_config.line_capacity = 1024;

    // Point Mesh
    // 点群、LiDARデータ、デバッグ用の点等の描画に使用する。
    // static_point_capacityはStatic VBOに同時に保持可能な総点数を指定する。
    // dynamic_point_capacityは1フレーム内でDynamic VBOに書き込む総点数の上限を指定する。1点につき1頂点を使用する。
    // Static Geometryは個別に解放されるまでVBO上に保持される。
    // Dynamic Geometryはフレーム単位でGPU Allocationが一括解放される。
    // 複数の点群を描画する場合は、各点群の点数の合計を考慮して設定する。
    config_->gpu_buffer_config.static_point_max_allocation_count = 512;
    config_->gpu_buffer_config.static_point_capacity = 1024;
    config_->gpu_buffer_config.dynamic_point_capacity = 1024;

    // UI Mesh
    // アイコン、背景画像、UI Panel等の描画に使用する。
    // ui_capacityはGPU Bufferに同時に保持可能な総UI Geometry数を指定する。
    // 1 UI Geometryにつき4頂点、6 Indexを使用する。
    // VBO Size = ui_capacity * 4 * sizeof(ui_vertex_t)
    // EBO Size = ui_capacity * 6 * sizeof(uint16_t)
    // max_allocation_countはVBO/EBOそれぞれの最大同時Allocation数を指定する。
    // Textureを共有する場合、UI Geometry数とTexture数は一致する必要はない。
    config_->gpu_buffer_config.ui_capacity = 128;
    config_->gpu_buffer_config.ui_max_allocation_count = 32;

    // Untextured Mesh
    // STL Model等のTextureを使用しない3D Geometryの描画に使用する。
    // vertex_capacityはVBOに同時に保持可能な総頂点数を指定する。
    // 現行のNon-indexed Triangle描画では1 Triangleにつき3頂点を使用する。
    // 例えば100万TriangleのModelを保持するには300万頂点分の容量が必要となる。
    // 複数のModelを同時に保持する場合は、各Modelの頂点数の合計を考慮する。
    // VBO Size = vertex_capacity * sizeof(point_normal_vertex_t)
    // Geometry数やMaterial数とは独立してGPU Buffer容量を設定する。
    config_->gpu_buffer_config.point_normal_max_allocation_count = 512;
    config_->gpu_buffer_config.point_normal_triangle_capacity = 32 * 1024 * 1024;

    // UI Text Mesh
    // 固定文字列、FPS表示、センサー値等の文字描画に使用する。
    // static_glyph_capacityはStatic VBOに同時に保持可能な総Glyph数を指定する。
    // dynamic_glyph_capacityは1フレーム内で生成する総Glyph数の上限を指定する。
    // 1 Glyphにつき4頂点、6 Indexを使用する。
    // Static/Dynamic VBOは独立し、EBOは両者で共用する。
    // EBOの容量はStatic/Dynamic Glyph Capacityの大きい方から決定される。
    // U16 Indexを使用するため、各Glyph Capacityの上限は16384となる。
    config_->gpu_buffer_config.static_glyph_capacity = 1024;
    config_->gpu_buffer_config.dynamic_glyph_capacity = 1024;
    config_->gpu_buffer_config.static_glyph_max_allocation_count = 512;

    // Textured Mesh
    config_->gpu_buffer_config.textured_geometry_vertex_capacity = 1024;
    config_->gpu_buffer_config.textured_geometry_index_capacity = 4096;
    config_->gpu_buffer_config.textured_mesh_max_allocation_count = 32;
}

static application_result_t keybinds_initialize(application_state_t* state_) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(state_, ret, APPLICATION_INVALID_ARGUMENT);

    // Diagnostics.
    state_->diag_config.runtime_status_report = KEY_1;
    state_->diag_config.validation_report = KEY_2;

    // Scene Select.
    state_->sample_robot_scene_keybind = KEY_3;
    state_->stl_viewer_scene_keybind = KEY_4;
    state_->test_scene_keybind = KEY_5;
    state_->brokenstoneslab_keybind = KEY_6;

    // Sample Robot Scene.
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_FORWARD].key = KEY_W;         // カメラ前進コマンド(キーバインド: KEY_W)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_BACKWARD].key = KEY_S;        // カメラ後進コマンド(キーバインド: KEY_S)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_RIGHT].key = KEY_D;           // カメラ右移動コマンド(キーバインド: KEY_D)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_LEFT].key = KEY_A;            // カメラ左移動コマンド(キーバインド: KEY_A)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_UP].key = KEY_E;              // カメラ上方向移動コマンド(キーバインド: KEY_E)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_DOWN].key = KEY_Q;            // カメラ下方向移動コマンド(キーバインド: KEY_Q)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_PITCH_PLUS].key = KEY_UP;      // カメラピッチ方向(+)回転コマンド(キーバインド: KEY_UP)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_PITCH_MINUS].key = KEY_DOWN;   // カメラピッチ方向(-)回転コマンド(キーバインド: KEY_DOWN)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_YAW_PLUS].key = KEY_LEFT;      // カメラヨー方向(+)回転コマンド(キーバインド: KEY_LEFT)
    state_->sample_robot_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_YAW_MINUS].key = KEY_RIGHT;    // カメラヨー方向(-)回転コマンド(キーバインド: KEY_RIGHT)

    // Test Scene.
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_FORWARD].key = KEY_W;         // カメラ前進コマンド(キーバインド: KEY_W)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_BACKWARD].key = KEY_S;        // カメラ後進コマンド(キーバインド: KEY_S)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_RIGHT].key = KEY_D;           // カメラ右移動コマンド(キーバインド: KEY_D)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_LEFT].key = KEY_A;            // カメラ左移動コマンド(キーバインド: KEY_A)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_UP].key = KEY_E;              // カメラ上方向移動コマンド(キーバインド: KEY_E)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_DOWN].key = KEY_Q;            // カメラ下方向移動コマンド(キーバインド: KEY_Q)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_PITCH_PLUS].key = KEY_UP;      // カメラピッチ方向(+)回転コマンド(キーバインド: KEY_UP)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_PITCH_MINUS].key = KEY_DOWN;   // カメラピッチ方向(-)回転コマンド(キーバインド: KEY_DOWN)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_YAW_PLUS].key = KEY_LEFT;      // カメラヨー方向(+)回転コマンド(キーバインド: KEY_LEFT)
    state_->test_scene_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_YAW_MINUS].key = KEY_RIGHT;    // カメラヨー方向(-)回転コマンド(キーバインド: KEY_RIGHT)

    // BrokenStoneSlab Scene.
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_FORWARD].key = KEY_W;         // カメラ前進コマンド(キーバインド: KEY_W)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_BACKWARD].key = KEY_S;        // カメラ後進コマンド(キーバインド: KEY_S)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_RIGHT].key = KEY_D;           // カメラ右移動コマンド(キーバインド: KEY_D)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_LEFT].key = KEY_A;            // カメラ左移動コマンド(キーバインド: KEY_A)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_UP].key = KEY_E;              // カメラ上方向移動コマンド(キーバインド: KEY_E)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_MOVE_DOWN].key = KEY_Q;            // カメラ下方向移動コマンド(キーバインド: KEY_Q)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_PITCH_PLUS].key = KEY_UP;      // カメラピッチ方向(+)回転コマンド(キーバインド: KEY_UP)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_PITCH_MINUS].key = KEY_DOWN;   // カメラピッチ方向(-)回転コマンド(キーバインド: KEY_DOWN)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_YAW_PLUS].key = KEY_LEFT;      // カメラヨー方向(+)回転コマンド(キーバインド: KEY_LEFT)
    state_->brokenstoneslab_config.flight_camera_keybinds[FLIGHT_CAMERA_COMMAND_ROT_YAW_MINUS].key = KEY_RIGHT;    // カメラヨー方向(-)回転コマンド(キーバインド: KEY_RIGHT)

    ret = APPLICATION_SUCCESS;

cleanup:
    return ret;
}

static application_result_t directory_path_initialize(fs_path_t** out_executable_directory_, fs_path_t** out_asset_root_path_) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;

    fs_path_t* tmp_executable_directory_path = NULL;
    fs_path_t* tmp_asset_root_path = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(out_executable_directory_, ret, APPLICATION_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_asset_root_path_, ret, APPLICATION_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_executable_directory_, ret, APPLICATION_BAD_OPERATION);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_asset_root_path_, ret, APPLICATION_BAD_OPERATION);

    ret_fs_path = fs_path_create_from_executable_directory(&tmp_executable_directory_path);
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = application_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("directory_path_initialize(%s) - fs_path_create_from_executable_directory failed.", application_result_to_str(ret));
        goto cleanup;
    }

    ret_fs_path = fs_path_create(&tmp_asset_root_path, fs_path_fullpath_get(tmp_executable_directory_path), "../..", "assets", NULL);
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = application_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("directory_path_initialize(%s) - fs_path_create failed.", application_result_to_str(ret));
        goto cleanup;
    }

    *out_executable_directory_ = tmp_executable_directory_path;
    *out_asset_root_path_ = tmp_asset_root_path;
    tmp_executable_directory_path = NULL;
    tmp_asset_root_path = NULL;

    ret = APPLICATION_SUCCESS;

cleanup:
    if(APPLICATION_DATA_CORRUPTED == ret || APPLICATION_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_executable_directory_path) {
        fs_path_destroy(&tmp_executable_directory_path);
    }
    if(NULL != tmp_asset_root_path) {
        fs_path_destroy(&tmp_asset_root_path);
    }
    return ret;
}
