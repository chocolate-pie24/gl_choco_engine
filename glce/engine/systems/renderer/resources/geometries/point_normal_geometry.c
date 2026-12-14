// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup resource
 *
 * @file point_normal_geometry.c
 * @author chocolate-pie24
 * @brief untextured_meshシェーダーが描画する形状データのCPU側リソースを操作するモジュールAPIの実装
 *
 * @note untextured_mesh_shader: 光源・法線・材質色などを使って、陰影付きでmeshを描画するためのシェーダー
 *
 * @todo カバレッジ改善
 *
 * @date 2026-06-04
 *
 */
#include "engine/systems/renderer/resources/geometries/point_normal_geometry.h"

#include <stddef.h>
#include <stdint.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"
#include "engine/core/geometry_primitive/aabb_3d.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_err_utils.h"

/*
 * Module Internal Contract
 *
 * Canonical state:
 * - vertex_countは0より大きい。
 * - vertex_countは3の倍数であり、連続する3頂点を1つの三角形として扱う。
 * - vertex_count * sizeof(point_normal_vertex_t)はsize_tで表現可能である。
 * - verticesはNULLではない。
 * - verticesはvertex_count個のpoint_normal_vertex_tを保持可能な連続storageを参照する。
 * - verticesに格納される各point_normal_vertex_tはcanonical stateを満たす。
 *
 * Representation / Ownership:
 * - verticesが指すstorageはGeneral Allocatorから取得したlive allocationである。
 * - Point Normal Geometry moduleはverticesのownershipを単独で保持し、
 *   geometry objectのlifetimeとともにそのstorageのlifetimeを管理する。
 * - point_normal_geometry_t object自身とverticesが指すvertex storageは、
 *   それぞれ独立したallocationとして保持する。
 *
 * AI支援:
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */

// ============================================================
// Private Type Definitions
// ============================================================
/**
 * @brief point_normal_geometry内部状態管理構造体
 *
 */
struct point_normal_geometry {
    gpu_buffer_range_t vbo_range;
    aabb_3d_t* local_aabb;
};

// ============================================================
// Private Function Declarations
// ============================================================

// ============================================================
// Public API
// ============================================================

geometry_result_t point_normal_geometry_create_from_vertices(gpu_buffer_manager_t* vbo_manager_, size_t vertex_count_, const point_normal_vertex_t* vertices_, bool create_aabb_, point_normal_geometry_t** out_geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    aabb_3d_result_t ret_aabb = AABB_3D_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    point_normal_geometry_t* tmp_geometry = NULL;
    aabb_3d_t* tmp_aabb = NULL;
    size_t gpu_write_size = 0;
    range_allocation_t gpu_alloc_info = { 0 };
    gpu_buffer_range_t gpu_buffer_range = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_geometry_, ret, GEOMETRY_BAD_OPERATION);
    if(0 == vertex_count_ || 0 != (vertex_count_ % 3)) {
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_create_from_vertices(%s) - Provided vertex_count_ is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(vertex_count_, sizeof(point_normal_vertex_t), &gpu_write_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("point_normal_geometry_create_from_vertices(%s) - CPU-side vertex array size overflow. vertex_count = %zu, vertex_size = %zu.", geometry_result_to_str(ret), vertex_count_, sizeof(point_normal_vertex_t));
        goto cleanup;
    }

    // Prepare.
    // 一時リソース確保
    ret_general_allocator = general_allocator_allocate(sizeof(point_normal_geometry_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_geometry);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("point_normal_geometry_create_from_vertices(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(create_aabb_) {
        ret_general_allocator = general_allocator_allocate(sizeof(aabb_3d_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_aabb);
        if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
            ret = geometry_result_convert_general_allocator(ret_general_allocator);
            ERROR_MESSAGE("point_normal_geometry_create_from_vertices(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
            goto cleanup;
        }

        ret_aabb = aabb_3d_initialize_from_point_normal_vertices(vertices_, vertex_count_, tmp_aabb);
        if(AABB_3D_SUCCESS != ret_aabb) {
            ret = geometry_result_convert_aabb_3d(ret_aabb);
            ERROR_MESSAGE("point_normal_geometry_create_from_vertices(%s) - aabb_3d_initialize_from_point_normal_vertices failed.", geometry_result_to_str(ret));
            goto cleanup;
        }
    }

    // Vertex情報GPU書き込み
    ret_buffer_manager = gpu_buffer_manager_write(vbo_manager_, gpu_write_size, (const void*)vertices_, &gpu_alloc_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("point_normal_geometry_create_from_vertices(%s) - gpu_buffer_manager_write failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(0 != (gpu_alloc_info.offset % sizeof(point_normal_vertex_t))) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_create_from_vertices(%s) - GPU Allocation information is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    gpu_buffer_range.allocation_info = gpu_alloc_info;
    gpu_buffer_range.draw_range.first = gpu_alloc_info.offset / sizeof(point_normal_vertex_t);
    gpu_buffer_range.draw_range.count = vertex_count_;

    tmp_geometry->local_aabb = tmp_aabb;
    tmp_geometry->vbo_range = gpu_buffer_range;

    // Postconditions.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_is_valid(tmp_geometry)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_create_from_vertices(%s) - Postcondition validation failed for 'tmp_geometry'.", geometry_result_to_str(ret));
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

geometry_result_t point_normal_geometry_destroy(gpu_buffer_manager_t* vbo_manager_, point_normal_geometry_t** geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_is_valid(*geometry_)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_destroy(%s) - Provided geometry_ is corrupted.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &(*geometry_)->vbo_range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("point_normal_geometry_destroy(%s) - gpu_buffer_manager_free failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    // gpu_buffer_manager_freeに失敗した場合は以下は解放しない
    if(NULL != (*geometry_)->local_aabb) {
        general_allocator_free((void**)&(*geometry_)->local_aabb, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    general_allocator_free((void**)geometry_, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

geometry_result_t point_normal_geometry_local_aabb_get(const point_normal_geometry_t* geometry_, aabb_3d_t* out_aabb_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_, ret, GEOMETRY_INVALID_ARGUMENT);
    if(NULL == geometry_->local_aabb) {
        ret = GEOMETRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_local_aabb_get(%s) - Provided geometry_ has no aabb.", geometry_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_ = *geometry_->local_aabb;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

geometry_result_t point_normal_geometry_draw_range_get(const point_normal_geometry_t* geometry_, draw_range_t* out_draw_range_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_draw_range_, ret, GEOMETRY_INVALID_ARGUMENT);

    *out_draw_range_ = geometry_->vbo_range.draw_range;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

bool point_normal_geometry_is_valid(const point_normal_geometry_t* geometry_) {
    if(NULL == geometry_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(geometry_)) {
        return false;
    }
    if(NULL != geometry_->local_aabb && !general_allocator_ptr_is_allocated(geometry_->local_aabb)) {
        return false;
    }

    if(!gpu_buffer_range_is_valid(&geometry_->vbo_range)) {
        return false;
    }
    if(NULL != geometry_->local_aabb && !aabb_3d_is_valid(geometry_->local_aabb)) {
        return false;
    }

    const draw_range_t* draw_range = &geometry_->vbo_range.draw_range;
    const range_allocation_t* allocation_info = &geometry_->vbo_range.allocation_info;
    if(0 != (draw_range->count % 3)) {
        return false;
    }
    if(0 != (allocation_info->offset % sizeof(point_normal_vertex_t))) {
        return false;
    }
    if(draw_range->first != (allocation_info->offset / sizeof(point_normal_vertex_t))) {
        return false;
    }
    if(draw_range->count > (allocation_info->allocated_size / sizeof(point_normal_vertex_t))) {
        return false;
    }

    return true;
}
