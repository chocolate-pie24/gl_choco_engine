// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/geometries/dynamic_point_geometry.h"

#include <stddef.h>
#include <stdbool.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"   // TODO: frame_allocatorに変更する

#include "engine/core/geometry_primitive/vertex.h"
#include "engine/core/geometry_primitive/aabb_3d.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/linear_gpu_buffer_manager.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_err_utils.h"

// ============================================================
// Private Type Definitions
// ============================================================
/**
 * @brief dynamic_point_geometry内部状態管理構造体
 *
 */
struct dynamic_point_geometry {
    size_t vertex_count;
    size_t buffer_offset;
    aabb_3d_t* local_aabb;
};

// ============================================================
// Public API
// ============================================================

geometry_result_t dynamic_point_geometry_create_from_vertices(linear_gpu_buffer_manager_t* vbo_manager_, size_t vertex_count_, const point_vertex_t* vertices_, bool create_aabb_, dynamic_point_geometry_t** out_geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    aabb_3d_result_t ret_aabb = AABB_3D_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    dynamic_point_geometry_t* tmp_geometry = NULL;
    aabb_3d_t* tmp_aabb = NULL;
    size_t gpu_write_size = 0;
    size_t buffer_offset = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_geometry_, ret, GEOMETRY_BAD_OPERATION);
    if(0 == vertex_count_) {
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("dynamic_point_geometry_create_from_vertices(%s) - Provided vertex_count_ is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(vertex_count_, sizeof(point_vertex_t), &gpu_write_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("dynamic_point_geometry_create_from_vertices(%s) - vertex array size overflow. vertex_count = %zu, vertex_size = %zu.", geometry_result_to_str(ret), vertex_count_, sizeof(point_vertex_t));
        goto cleanup;
    }

    // Prepare.
    // 一時リソース確保
    // TODO: 将来的にrenderer frontendにframeallocatorを持たせ、それを渡す形式のallocationに変更する
    ret_general_allocator = general_allocator_allocate(sizeof(dynamic_point_geometry_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_geometry);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("dynamic_point_geometry_create_from_vertices(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(create_aabb_) {
        ret_general_allocator = general_allocator_allocate(sizeof(aabb_3d_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_aabb);
        if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
            ret = geometry_result_convert_general_allocator(ret_general_allocator);
            ERROR_MESSAGE("dynamic_point_geometry_create_from_vertices(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
            goto cleanup;
        }

        ret_aabb = aabb_3d_initialize_from_point_vertices(vertices_, vertex_count_, tmp_aabb);
        if(AABB_3D_SUCCESS != ret_aabb) {
            ret = geometry_result_convert_aabb_3d(ret_aabb);
            ERROR_MESSAGE("dynamic_point_geometry_create_from_vertices(%s) - aabb_3d_initialize_from_point_vertices failed.", geometry_result_to_str(ret));
            goto cleanup;
        }
    }

    // Vertex情報GPU書き込み
    ret_buffer_manager = linear_gpu_buffer_manager_write(vbo_manager_, gpu_write_size, (const void*)vertices_, &buffer_offset);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("dynamic_point_geometry_create_from_vertices(%s) - linear_gpu_buffer_manager_write failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(0 != (buffer_offset % sizeof(point_vertex_t))) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("dynamic_point_geometry_create_from_vertices(%s) - GPU Allocation information is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }

    tmp_geometry->buffer_offset = buffer_offset;
    tmp_geometry->vertex_count = vertex_count_;
    tmp_geometry->local_aabb = tmp_aabb;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!dynamic_point_geometry_is_valid(tmp_geometry)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("dynamic_point_geometry_create_from_vertices(%s) - Result validation failed for 'tmp_geometry'.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_geometry_ = tmp_geometry;
    tmp_geometry = NULL;
    tmp_aabb = NULL;

    ret = GEOMETRY_SUCCESS;

cleanup:
    if(GEOMETRY_DATA_CORRUPTED != ret) {
        if(NULL != tmp_aabb) {
            general_allocator_free((void**)&tmp_aabb, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
        }
        if(NULL != tmp_geometry) {
            general_allocator_free((void**)&tmp_geometry, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
        }
    }
    return ret;
}

geometry_result_t dynamic_point_geometry_destroy(dynamic_point_geometry_t** geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!dynamic_point_geometry_is_valid(*geometry_)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("dynamic_point_geometry_destroy(%s) - Provided *geometry_ is corrupted.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    if(NULL != (*geometry_)->local_aabb) {
        general_allocator_free((void**)&(*geometry_)->local_aabb, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    general_allocator_free((void**)geometry_, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

geometry_result_t dynamic_point_geometry_local_aabb_get(const dynamic_point_geometry_t* geometry_, aabb_3d_t* out_aabb_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_, ret, GEOMETRY_INVALID_ARGUMENT);
    if(NULL == geometry_->local_aabb) {
        ret = GEOMETRY_BAD_OPERATION;
        ERROR_MESSAGE("dynamic_point_geometry_local_aabb_get(%s) - Provided geometry_ has no aabb.", geometry_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_ = *geometry_->local_aabb;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

geometry_result_t dynamic_point_geometry_draw_range_get(const dynamic_point_geometry_t* geometry_, draw_range_t* out_draw_range_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_draw_range_, ret, GEOMETRY_INVALID_ARGUMENT);

    out_draw_range_->first = geometry_->buffer_offset / sizeof(point_vertex_t);
    out_draw_range_->count = geometry_->vertex_count;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

bool dynamic_point_geometry_is_valid(const dynamic_point_geometry_t* geometry_) {
    size_t gpu_write_size = 0;
    size_t buffer_end = 0;

    if(NULL == geometry_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(geometry_)) {
        return false;
    }

    if(0 == geometry_->vertex_count) {
        return false;
    }
    if(0 != (geometry_->buffer_offset % sizeof(point_vertex_t))) {
        return false;
    }
    if(!size_mul_checked(geometry_->vertex_count, sizeof(point_vertex_t), &gpu_write_size)) {
        return false;
    }
    if(!size_add_checked(geometry_->buffer_offset, gpu_write_size, &buffer_end)) {
        return false;
    }

    if(NULL != geometry_->local_aabb && !general_allocator_ptr_is_allocated(geometry_->local_aabb)) {
        return false;
    }
    if(NULL != geometry_->local_aabb && !aabb_3d_is_valid(geometry_->local_aabb)) {
        return false;
    }

    return true;
}
