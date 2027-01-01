// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/model_3d/mesh_map/untextured_model_mesh_map.h"

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "config/build_config.h"

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"
#include "engine/base/linmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/systems/renderer/resources/meshes/line_mesh.h"
#include "engine/systems/renderer/resources/meshes/untextured_mesh.h"

#include "engine/systems/renderer/render_packet/core/render_packet_types.h"
#include "engine/systems/renderer/render_packet/render_packet.h"

#include "engine/systems/renderer/renderer_frontend/renderer_frontend.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/line_mesh_resource_operation.h"
#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/untextured_mesh_resource_operation.h"

#include "engine/model_3d/core/model_3d_types.h"
#include "engine/model_3d/core/model_3d_err_utils.h"
#include "engine/model_3d/transform_tree/model_3d_transform_tree.h"

typedef struct {
    uint16_t coordinate_id;

    untextured_mesh_t mesh;
    line_mesh_t debug_aabb_mesh;

    float debug_axis_length;
} mesh_binding_t;

struct untextured_model_mesh_map {
    size_t coordinate_count;

    size_t mesh_count;
    mesh_binding_t* mesh_bindings;

    bool debug_aabb_created;

    float representative_axis_length;   // Debug Axis座標軸長さ代表寸法(Meshを持たない座標系に適用する)
};

model_3d_result_t untextured_model_mesh_map_create(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, const model_3d_config_t* config_, bool create_debug_aabb_, vec4u8_t debug_aabb_color_, untextured_model_mesh_map_t** out_mesh_map_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    untextured_model_mesh_map_t* tmp_mesh_map = NULL;

    size_t mesh_bindings_allocation_size = 0;
    size_t imported_untextured_mesh_count = 0;
    size_t imported_line_mesh_count = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_map_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_mesh_map_, ret, MODEL_3D_BAD_OPERATION);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!model_3d_config_is_valid(config_)) {
        ret = MODEL_3D_INVALID_ARGUMENT;
        ERROR_MESSAGE("untextured_model_mesh_map_create(%s) - Provided config_ is not valid.", model_3d_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!size_mul_checked(config_->mesh_count, sizeof(mesh_binding_t), &mesh_bindings_allocation_size)) {
        ret = MODEL_3D_OVERFLOW;
        ERROR_MESSAGE("untextured_model_mesh_map_create(%s) - Mesh binding array overflow.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Resource Allocation.
    ret_general_allocator = general_allocator_allocate(sizeof(untextured_model_mesh_map_t), GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_mesh_map);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("untextured_model_mesh_map_create(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_general_allocator = general_allocator_allocate(mesh_bindings_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_mesh_map->mesh_bindings);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("untextured_model_mesh_map_create(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    tmp_mesh_map->mesh_count = config_->mesh_count;
    for(size_t i = 0; i != config_->mesh_count; ++i) {
        tmp_mesh_map->mesh_bindings[i].coordinate_id = config_->mesh_bindings[i].coordinate_id;
        ret_renderer_frontend = renderer_frontend_untextured_mesh_import(renderer_frontend_, asset_root_path_, config_->mesh_bindings[i].mesh_subdirectory, config_->mesh_bindings[i].mesh_resource_name, &tmp_mesh_map->mesh_bindings[i].mesh);
        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = model_3d_result_convert_renderer_frontend(ret_renderer_frontend);
            ERROR_MESSAGE("untextured_model_mesh_map_create(%s) - renderer_frontend_untextured_mesh_import failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }
        imported_untextured_mesh_count++;

        if(create_debug_aabb_) {
            ret_renderer_frontend = renderer_frontend_untextured_mesh_aabb_mesh_create(renderer_frontend_, &tmp_mesh_map->mesh_bindings[i].mesh, debug_aabb_color_, &tmp_mesh_map->mesh_bindings[i].debug_aabb_mesh);
            if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
                ret = model_3d_result_convert_renderer_frontend(ret_renderer_frontend);
                ERROR_MESSAGE("untextured_model_mesh_map_create(%s) - renderer_frontend_untextured_mesh_aabb_mesh_create failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            imported_line_mesh_count++;
        }
    }
    tmp_mesh_map->debug_aabb_created = create_debug_aabb_;
    tmp_mesh_map->coordinate_count = config_->coordinate_count;

    // Output.
    *out_mesh_map_ = tmp_mesh_map;
    tmp_mesh_map = NULL;

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_mesh_map && NULL != tmp_mesh_map->mesh_bindings) {
        for(size_t i = 0; i != imported_untextured_mesh_count; ++i) {
            ret_renderer_frontend = renderer_frontend_untextured_mesh_release(renderer_frontend_, &tmp_mesh_map->mesh_bindings[i].mesh);
            if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
                ret = MODEL_3D_DATA_CORRUPTED;
                ERROR_MESSAGE("untextured_model_mesh_map_create(%s) - Untextured mesh rollback failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        }
        for(size_t i = 0; i != imported_line_mesh_count; ++i) {
            ret_renderer_frontend = renderer_frontend_line_mesh_release(renderer_frontend_, &tmp_mesh_map->mesh_bindings[i].debug_aabb_mesh);
            if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
                ret = MODEL_3D_DATA_CORRUPTED;
                ERROR_MESSAGE("untextured_model_mesh_map_create(%s) - Line mesh rollback failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        }
        general_allocator_free((void**)&tmp_mesh_map->mesh_bindings, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    if(NULL != tmp_mesh_map) {
        general_allocator_free((void**)&tmp_mesh_map, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }

    return ret;
}

model_3d_result_t untextured_model_mesh_map_destroy(renderer_frontend_t* renderer_frontend_, untextured_model_mesh_map_t** mesh_map_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_renderer_frontend = RENDERER_FRONTEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_map_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*mesh_map_, ret, MODEL_3D_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!untextured_model_mesh_map_is_valid(*mesh_map_)) {
        ret = MODEL_3D_DATA_CORRUPTED;
        ERROR_MESSAGE("untextured_model_mesh_map_destroy(%s) - Precondition validation failed for mesh_map_.", model_3d_result_to_str(ret));
        goto cleanup;
    }
#endif

    for(size_t i = 0; i != (*mesh_map_)->mesh_count; ++i) {
        if((*mesh_map_)->debug_aabb_created) {
            ret_renderer_frontend = renderer_frontend_line_mesh_release(renderer_frontend_, &(*mesh_map_)->mesh_bindings[i].debug_aabb_mesh);
            if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
                ret = MODEL_3D_DATA_CORRUPTED;
                ERROR_MESSAGE("untextured_model_mesh_map_destroy(%s) - Debug AABB mesh release failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        }

        ret_renderer_frontend = renderer_frontend_untextured_mesh_release(renderer_frontend_, &(*mesh_map_)->mesh_bindings[i].mesh);
        if(RENDERER_FRONTEND_SUCCESS != ret_renderer_frontend) {
            ret = MODEL_3D_DATA_CORRUPTED;
            ERROR_MESSAGE("untextured_model_mesh_map_destroy(%s) - Untextured mesh release failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }
    }

    general_allocator_free((void**)&(*mesh_map_)->mesh_bindings, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    general_allocator_free((void**)mesh_map_, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

model_3d_result_t untextured_model_mesh_map_render_packet_push(const untextured_model_mesh_map_t* mesh_map_, const model_3d_transform_tree_t* tree_, bool show_debug_aabb_, render_packet_t* packet_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    render_packet_result_t ret_render_packet = RENDER_PACKET_INVALID_ARGUMENT;

    mat4x4f_t tmp_model_matrix = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(mesh_map_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(tree_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(packet_, ret, MODEL_3D_INVALID_ARGUMENT);
    if(show_debug_aabb_ && !mesh_map_->debug_aabb_created) {
        ret = MODEL_3D_BAD_OPERATION;
        ERROR_MESSAGE("untextured_model_mesh_map_render_packet_push(%s) - Debug AABB is not created.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    for(size_t i = 0; i != mesh_map_->mesh_count; ++i) {
        ret = model_3d_transform_tree_world_matrix_get(tree_, mesh_map_->mesh_bindings[i].coordinate_id, &tmp_model_matrix);
        if(MODEL_3D_SUCCESS != ret) {
            ERROR_MESSAGE("untextured_model_mesh_map_render_packet_push(%s) - model_3d_transform_tree_world_matrix_get failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }

        ret_render_packet = render_packet_untextured_mesh_push(&mesh_map_->mesh_bindings[i].mesh, &tmp_model_matrix, packet_);
        if(RENDER_PACKET_SUCCESS != ret_render_packet) {
            ret = model_3d_result_convert_render_packet(ret_render_packet);
            ERROR_MESSAGE("untextured_model_mesh_map_render_packet_push(%s) - render_packet_untextured_mesh_push failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }

        if(show_debug_aabb_) {
            ret_render_packet = render_packet_line_mesh_push(&mesh_map_->mesh_bindings[i].debug_aabb_mesh, &tmp_model_matrix, packet_);
            if(RENDER_PACKET_SUCCESS != ret_render_packet) {
                ret = model_3d_result_convert_render_packet(ret_render_packet);
                ERROR_MESSAGE("untextured_model_mesh_map_render_packet_push(%s) - render_packet_line_mesh_push failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        }
    }

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

model_3d_result_t untextured_model_mesh_map_draw_request_count_get(const untextured_model_mesh_map_t* mesh_map_, bool show_debug_aabb_, untextured_model_draw_request_count_t* out_requst_count_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    untextured_model_draw_request_count_t request_count = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(mesh_map_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_requst_count_, ret, MODEL_3D_INVALID_ARGUMENT);

    request_count.untextured_mesh_count = mesh_map_->mesh_count;
    if(mesh_map_->debug_aabb_created && show_debug_aabb_) {
        request_count.line_mesh_count = mesh_map_->mesh_count;
    } else {
        request_count.line_mesh_count = 0;
    }

    *out_requst_count_ = request_count;

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

// AI(Chat GPT) Generated.
bool untextured_model_mesh_map_is_valid(const untextured_model_mesh_map_t* mesh_map_) {
    size_t tmp_size = 0;

    if(NULL == mesh_map_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(mesh_map_)) {
        return false;
    }

    // Counts.
    if(0 == mesh_map_->coordinate_count ||
       UINT16_MAX < mesh_map_->coordinate_count ||
       0 == mesh_map_->mesh_count) {
        return false;
    }

    // Owned storage.
    if(NULL == mesh_map_->mesh_bindings ||
       (const void*)mesh_map_ == (const void*)mesh_map_->mesh_bindings) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(mesh_map_->mesh_bindings)) {
        return false;
    }
    if(!size_mul_checked(
            sizeof(mesh_binding_t),
            mesh_map_->mesh_count,
            &tmp_size)) {
        return false;
    }

#if ENABLE_VALID_DEEP == 1
    // Mesh bindings.
    for(size_t i = 0; i != mesh_map_->mesh_count; ++i) {
        if(0 == mesh_map_->mesh_bindings[i].coordinate_id ||
           mesh_map_->coordinate_count <
               mesh_map_->mesh_bindings[i].coordinate_id) {
            return false;
        }
    }
#endif

    return true;
}
