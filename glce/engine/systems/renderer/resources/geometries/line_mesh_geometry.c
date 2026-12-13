// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/geometries/line_mesh_geometry.h"

#include <stddef.h>
#include <stdint.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"
#include "engine/base/linmath.h"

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
 * - vertex_countは2の倍数であり、連続する2頂点を1本の線分の端点として扱う。
 * - vertex_count * sizeof(line_vertex_t)はsize_tで表現可能である。
 * - verticesはNULLではない。
 * - verticesはvertex_count個のline_vertex_tを保持可能な連続storageを参照する。
 * - verticesに格納される各line_vertex_tはcanonical stateを満たす。
 *
 * Representation / Ownership:
 * - verticesが指すstorageはGeneral Allocatorから取得したlive allocationである。
 * - Line Mesh Geometry moduleはverticesのownershipを単独で保持し、
 *   geometry objectのlifetimeとともにそのstorageのlifetimeを管理する。
 * - line_mesh_geometry_t object自身とverticesが指すvertex storageは、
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
 * @brief line_mesh_geometry内部状態管理構造体
 *
 */
struct line_mesh_geometry {
    gpu_buffer_range_t vbo_range;
    aabb_3d_t* local_aabb;
};

// ============================================================
// Private Function Declarations
// ============================================================

// ============================================================
// Public API
// ============================================================

geometry_result_t line_mesh_geometry_create_from_vertices(gpu_buffer_manager_t* vbo_manager_, size_t vertex_count_, const line_vertex_t* vertices_, bool create_aabb_, line_mesh_geometry_t** out_geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    aabb_3d_result_t ret_aabb = AABB_3D_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    line_mesh_geometry_t* tmp_geometry = NULL;
    aabb_3d_t* tmp_aabb = NULL;
    size_t gpu_write_size = 0;
    range_allocation_t gpu_alloc_info = { 0 };
    gpu_buffer_range_t gpu_buffer_range = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_geometry_, ret, GEOMETRY_BAD_OPERATION);
    if(0 == vertex_count_ || 0 != (vertex_count_ % 2)) {
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("line_mesh_geometry_create_from_vertices(%s) - Provided vertex_count_ is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(vertex_count_, sizeof(line_vertex_t), &gpu_write_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("line_mesh_geometry_create_from_vertices(%s) - vertex array size overflow. vertex_count = %zu, vertex_size = %zu.", geometry_result_to_str(ret), vertex_count_, sizeof(line_vertex_t));
        goto cleanup;
    }

    // Prepare.
    // 一時リソース確保
    ret_general_allocator = general_allocator_allocate(sizeof(line_mesh_geometry_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_geometry);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("line_mesh_geometry_create_from_vertices(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(create_aabb_) {
        ret_general_allocator = general_allocator_allocate(sizeof(aabb_3d_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_aabb);
        if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
            ret = geometry_result_convert_general_allocator(ret_general_allocator);
            ERROR_MESSAGE("line_mesh_geometry_create_from_vertices(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
            goto cleanup;
        }

        ret_aabb = aabb_3d_initialize_from_line_vertices(vertices_, vertex_count_, tmp_aabb);
        if(AABB_3D_SUCCESS != ret_aabb) {
            ret = geometry_result_convert_aabb_3d(ret_aabb);
            ERROR_MESSAGE("line_mesh_geometry_create_from_vertices(%s) - aabb_3d_initialize_from_line_vertices failed.", geometry_result_to_str(ret));
            goto cleanup;
        }
    }

    // Vertex情報GPU書き込み
    ret_buffer_manager = gpu_buffer_manager_write(vbo_manager_, gpu_write_size, (const void*)vertices_, &gpu_alloc_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("line_mesh_geometry_create_from_vertices(%s) - gpu_buffer_manager_write failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(0 != (gpu_alloc_info.offset % sizeof(line_vertex_t))) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("line_mesh_geometry_create_from_vertices(%s) - GPU Allocation information is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    gpu_buffer_range.allocation_info = gpu_alloc_info;
    gpu_buffer_range.draw_range.first = gpu_alloc_info.offset / sizeof(line_vertex_t);
    gpu_buffer_range.draw_range.count = vertex_count_;

    tmp_geometry->local_aabb = tmp_aabb;
    tmp_geometry->vbo_range = gpu_buffer_range;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!line_mesh_geometry_is_valid(tmp_geometry)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("line_mesh_geometry_create_from_vertices(%s) - Result validation failed for 'tmp_geometry'.", geometry_result_to_str(ret));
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

// geometry_result_t line_mesh_geometry_create_from_aabbs(size_t aabb_count_, const aabb_3d_t* aabbs_, vec4u8_t color_, line_mesh_geometry_t** out_geometry_) {
//     geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

//     general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
//     aabb_3d_result_t ret_aabb_3d = AABB_3D_INVALID_ARGUMENT;

//     line_mesh_geometry_t* tmp_geometry = NULL;
//     line_vertex_t* tmp_vertices = NULL;

//     size_t vertex_count = 0;
//     size_t allocation_size = 0;

//     // Preconditions.
//     IF_ARG_NULL_GOTO_CLEANUP(aabbs_, ret, GEOMETRY_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(out_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
//     IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_geometry_, ret, GEOMETRY_BAD_OPERATION);
//     if(0 == aabb_count_) {
//         ret = GEOMETRY_INVALID_ARGUMENT;
//         ERROR_MESSAGE("line_mesh_geometry_create_from_aabbs(%s) - Provided aabb_count_ is not valid.", geometry_result_to_str(ret));
//         goto cleanup;
//     }
//     if(!size_mul_checked(aabb_count_, 24, &vertex_count)) {
//         ret = GEOMETRY_OVERFLOW;
//         ERROR_MESSAGE("line_mesh_geometry_create_from_aabbs(%s) - CPU-side vertex array size overflow. aabb_count = %zu.", geometry_result_to_str(ret), aabb_count_);
//         goto cleanup;
//     }
//     if(!size_mul_checked(vertex_count, sizeof(line_vertex_t), &allocation_size)) {
//         ret = GEOMETRY_OVERFLOW;
//         ERROR_MESSAGE("line_mesh_geometry_create_from_aabbs(%s) - CPU-side vertex array size overflow. vertex_count = %zu, vertex_size = %zu.", geometry_result_to_str(ret), vertex_count, sizeof(line_vertex_t));
//         goto cleanup;
//     }

//     // Prepare.
//     // 一時リソース確保
//     ret_general_allocator = general_allocator_allocate(sizeof(line_mesh_geometry_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_geometry);
//     if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
//         ret = geometry_result_convert_general_allocator(ret_general_allocator);
//         ERROR_MESSAGE("line_mesh_geometry_create_from_aabbs(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
//         goto cleanup;
//     }

//     ret_general_allocator = general_allocator_allocate(allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_vertices);
//     if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
//         ret = geometry_result_convert_general_allocator(ret_general_allocator);
//         ERROR_MESSAGE("line_mesh_geometry_create_from_aabbs(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
//         goto cleanup;
//     }

//     // 頂点情報ビルド
//     for(size_t i = 0, ii = 0; i != aabb_count_; ++i, ii += 24) {
//         vec3f_t aabb_vertices[8] = { 0 };
//         ret_aabb_3d = aabb_3d_vertices_get(&aabbs_[i], aabb_vertices);
//         if(AABB_3D_SUCCESS != ret_aabb_3d) {
//             ret = geometry_result_convert_aabb_3d(ret_aabb_3d);
//             ERROR_MESSAGE("line_mesh_geometry_create_from_aabbs(%s) - Failed to get AABB vertices from aabbs_[%zu].", geometry_result_to_str(ret), i);
//             goto cleanup;
//         }

//         tmp_vertices[ii].position = aabb_vertices[0]; tmp_vertices[ii + 1].position = aabb_vertices[1]; // p0 - p1
//         tmp_vertices[ii + 2].position = aabb_vertices[1]; tmp_vertices[ii + 3].position = aabb_vertices[2]; // p1 - p2
//         tmp_vertices[ii + 4].position = aabb_vertices[2]; tmp_vertices[ii + 5].position = aabb_vertices[3]; // p2 - p3
//         tmp_vertices[ii + 6].position = aabb_vertices[3]; tmp_vertices[ii + 7].position = aabb_vertices[0]; // p3 - p0

//         tmp_vertices[ii + 8].position = aabb_vertices[0]; tmp_vertices[ii + 9].position = aabb_vertices[4]; // p0 - p4
//         tmp_vertices[ii + 10].position = aabb_vertices[1]; tmp_vertices[ii + 11].position = aabb_vertices[5]; // p1 - p5
//         tmp_vertices[ii + 12].position = aabb_vertices[2]; tmp_vertices[ii + 13].position = aabb_vertices[6]; // p2 - p6
//         tmp_vertices[ii + 14].position = aabb_vertices[3]; tmp_vertices[ii + 15].position = aabb_vertices[7]; // p3 - p7

//         tmp_vertices[ii + 16].position = aabb_vertices[4]; tmp_vertices[ii + 17].position = aabb_vertices[5]; // p4 - p5
//         tmp_vertices[ii + 18].position = aabb_vertices[5]; tmp_vertices[ii + 19].position = aabb_vertices[6]; // p5 - p6
//         tmp_vertices[ii + 20].position = aabb_vertices[6]; tmp_vertices[ii + 21].position = aabb_vertices[7]; // p6 - p7
//         tmp_vertices[ii + 22].position = aabb_vertices[7]; tmp_vertices[ii + 23].position = aabb_vertices[4]; // p7 - p4

//         for(size_t j = 0; j != 24; ++j) {
//             tmp_vertices[ii + j].color = color_;
//         }
//     }

//     // geometry初期化
//     tmp_geometry->vertices = tmp_vertices;
//     tmp_geometry->vertex_count = vertex_count;

//     // Postconditions.
// #if defined(DEBUG_BUILD) || defined(TEST_BUILD)
//     if(!line_mesh_geometry_is_valid(tmp_geometry)) {
//         ret = GEOMETRY_DATA_CORRUPTED;
//         ERROR_MESSAGE("line_mesh_geometry_create_from_aabbs(%s) - Postcondition validation failed for 'tmp_geometry'.", geometry_result_to_str(ret));
//         goto cleanup;
//     }
// #endif

//     // Output.
//     *out_geometry_ = tmp_geometry;
//     tmp_geometry = NULL;
//     tmp_vertices = NULL;

//     ret = GEOMETRY_SUCCESS;

// cleanup:
//     if(GEOMETRY_DATA_CORRUPTED != ret) {
//         if(NULL != tmp_vertices) {
//             general_allocator_free((void**)&tmp_vertices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
//         }
//         if(NULL != tmp_geometry) {
//             general_allocator_free((void**)&tmp_geometry, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
//         }
//     }
//     return ret;
// }

geometry_result_t line_mesh_geometry_destroy(gpu_buffer_manager_t* vbo_manager_, line_mesh_geometry_t** geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;;

    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!line_mesh_geometry_is_valid(*geometry_)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("line_mesh_geometry_destroy(%s) - Provided *geometry_ is corrupted.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &(*geometry_)->vbo_range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("line_mesh_geometry_destroy(%s) - gpu_buffer_manager_free failed.", geometry_result_to_str(ret));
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

geometry_result_t line_mesh_geometry_local_aabb_get(const line_mesh_geometry_t* geometry_, aabb_3d_t* out_aabb_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_, ret, GEOMETRY_INVALID_ARGUMENT);
    if(NULL == geometry_->local_aabb) {
        ret = GEOMETRY_BAD_OPERATION;
        ERROR_MESSAGE("line_mesh_geometry_local_aabb_get(%s) - Provided geometry_ has no aabb.", geometry_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_ = *geometry_->local_aabb;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

geometry_result_t line_mesh_geometry_draw_range_get(const line_mesh_geometry_t* geometry_, draw_range_t* out_draw_range_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_draw_range_, ret, GEOMETRY_INVALID_ARGUMENT);

    *out_draw_range_ = geometry_->vbo_range.draw_range;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

// geometry_result_t line_mesh_geometry_vertices_get(const line_mesh_geometry_t* geometry_, const line_vertex_t** out_vertices_, size_t* out_vertex_count_) {
//     geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

//     // Preconditions.
//     IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(out_vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
//     IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_vertices_, ret, GEOMETRY_BAD_OPERATION);
//     IF_ARG_NULL_GOTO_CLEANUP(out_vertex_count_, ret, GEOMETRY_INVALID_ARGUMENT);
// #if defined(DEBUG_BUILD) || defined(TEST_BUILD)
//     if(!line_mesh_geometry_is_valid(geometry_)) {
//         ret = GEOMETRY_DATA_CORRUPTED;
//         ERROR_MESSAGE("line_mesh_geometry_vertices_get(%s) - Precondition validation failed for 'geometry_'.", geometry_result_to_str(ret));
//         goto cleanup;
//     }
// #endif

//     // Output.
//     *out_vertices_ = geometry_->vertices;
//     *out_vertex_count_ = geometry_->vertex_count;

//     ret = GEOMETRY_SUCCESS;

// cleanup:
//     return ret;
// }

bool line_mesh_geometry_is_valid(const line_mesh_geometry_t* geometry_) {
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
    if(0 != (draw_range->count % 2)) {
        return false;
    }
    if(0 != (allocation_info->offset % sizeof(line_vertex_t))) {
        return false;
    }
    if(draw_range->first != (allocation_info->offset / sizeof(line_vertex_t))) {
        return false;
    }
    if(draw_range->count > (allocation_info->allocated_size / sizeof(line_vertex_t))) {
        return false;
    }

    return true;
}
