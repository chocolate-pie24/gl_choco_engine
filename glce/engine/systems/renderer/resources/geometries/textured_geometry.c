// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/geometries/textured_geometry.h"

#include <stddef.h>
#include <stdint.h>

#include "config/build_config.h"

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

// ============================================================
// Private Type Definitions
// ============================================================

struct textured_geometry {
    gpu_buffer_range_t vbo_range;
    gpu_buffer_range_t ebo_range;
    aabb_3d_t* local_aabb;
};

// ============================================================
// Private Function Declarations
// ============================================================

// ============================================================
// Public API
// ============================================================

geometry_result_t textured_geometry_create_from_indexed_data(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, size_t vertex_count_, const textured_vertex_t* vertices_, size_t index_count_, const uint32_t* indices_, bool create_aabb_, textured_geometry_t** out_geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    aabb_3d_result_t ret_aabb = AABB_3D_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    textured_geometry_t* tmp_geometry = NULL;
    aabb_3d_t* tmp_aabb = NULL;

    size_t vertex_upload_size = 0;
    range_allocation_t vbo_alloc_info = { 0 };
    gpu_buffer_range_t vbo_range = { 0 };
    bool vbo_written = false;

    size_t index_upload_size = 0;
    range_allocation_t ebo_alloc_info = { 0 };
    gpu_buffer_range_t ebo_range = { 0 };
    bool ebo_written = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(indices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_geometry_, ret, GEOMETRY_BAD_OPERATION);
    if(0 == vertex_count_) {
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - Provided vertex_count_ is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(0 == index_count_ || 0 != (index_count_ % 3)) {
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - Provided index_count_ is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(index_count_, sizeof(uint32_t), &index_upload_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - CPU-side index array size overflow. index_count = %zu, index_size = %zu.", geometry_result_to_str(ret), index_count_, sizeof(uint32_t));
        goto cleanup;
    }
    if(!size_mul_checked(vertex_count_, sizeof(textured_vertex_t), &vertex_upload_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - CPU-side vertex array size overflow. vertex_count = %zu, vertex_size = %zu.", geometry_result_to_str(ret), vertex_count_, sizeof(textured_vertex_t));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
#if ENABLE_VALID_DEEP == 1
    for(size_t i = 0; i != index_count_; ++i) {
        if(indices_[i] >= vertex_count_) {
            ret = GEOMETRY_INVALID_ARGUMENT;
            ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - Index is out of vertex range.", geometry_result_to_str(ret));
            goto cleanup;
        }
    }
#endif
#endif

    // Prepare.
    // 一時リソース確保
    ret_general_allocator = general_allocator_allocate(sizeof(textured_geometry_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_geometry);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(create_aabb_) {
        ret_general_allocator = general_allocator_allocate(sizeof(aabb_3d_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_aabb);
        if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
            ret = geometry_result_convert_general_allocator(ret_general_allocator);
            ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
            goto cleanup;
        }

        ret_aabb = aabb_3d_initialize_from_textured_vertices(vertices_, vertex_count_, tmp_aabb);
        if(AABB_3D_SUCCESS != ret_aabb) {
            ret = geometry_result_convert_aabb_3d(ret_aabb);
            ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - aabb_3d_initialize_from_textured_vertices failed.", geometry_result_to_str(ret));
            goto cleanup;
        }
    }

    // Vertex情報GPU書き込み
    ret_buffer_manager = gpu_buffer_manager_write(vbo_manager_, vertex_upload_size, (const void*)vertices_, &vbo_alloc_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - gpu_buffer_manager_write failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(0 != (vbo_alloc_info.offset % sizeof(textured_vertex_t))) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - GPU Allocation information is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    vbo_written = true;
    vbo_range.allocation_info = vbo_alloc_info;
    vbo_range.draw_range.first = vbo_alloc_info.offset / sizeof(textured_vertex_t);
    vbo_range.draw_range.count = vertex_count_;

    // Index情報GPU書き込み
    ret_buffer_manager = gpu_buffer_manager_write(ebo_manager_, index_upload_size, indices_, &ebo_alloc_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - Failed to import textured geometry. reason=ebo_write_failed, index_count=%zu", geometry_result_to_str(ret), index_count_);
        goto cleanup;
    }
    if(0 != (ebo_alloc_info.offset % sizeof(uint32_t))) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - GPU Allocation information is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    ebo_written = true;
    ebo_range.allocation_info = ebo_alloc_info;
    ebo_range.draw_range.first = ebo_alloc_info.offset / sizeof(uint32_t);
    ebo_range.draw_range.count = index_count_;

    tmp_geometry->local_aabb = tmp_aabb;
    tmp_geometry->vbo_range = vbo_range;
    tmp_geometry->ebo_range = ebo_range;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!textured_geometry_is_valid(tmp_geometry)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - Result validation failed for 'tmp_geometry'.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_geometry_ = tmp_geometry;
    tmp_geometry = NULL;
    tmp_aabb = NULL;

    ret = GEOMETRY_SUCCESS;

cleanup:
    if(GEOMETRY_DATA_CORRUPTED == ret || GEOMETRY_SUCCESS == ret) {
        return ret;
    }
    if(ebo_written) {
        ret_buffer_manager = gpu_buffer_manager_free(ebo_manager_, &ebo_alloc_info);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = GEOMETRY_DATA_CORRUPTED;
            ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - EBO rollback failed.", geometry_result_to_str(ret));
            return ret;
        }
    }
    if(vbo_written) {
        ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &vbo_alloc_info);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = GEOMETRY_DATA_CORRUPTED;
            ERROR_MESSAGE("textured_geometry_create_from_indexed_data(%s) - VBO rollback failed.", geometry_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_aabb) {
        general_allocator_free((void**)&tmp_aabb, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    if(NULL != tmp_geometry) {
        general_allocator_free((void**)&tmp_geometry, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    return ret;
}

geometry_result_t textured_geometry_destroy(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, textured_geometry_t** geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!textured_geometry_is_valid(*geometry_)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("textured_geometry_destroy(%s) - Provided geometry_ is corrupted.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &(*geometry_)->vbo_range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("textured_geometry_destroy(%s) - gpu_buffer_manager_free failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    ret_buffer_manager = gpu_buffer_manager_free(ebo_manager_, &(*geometry_)->ebo_range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("textured_geometry_destroy(%s) - gpu_buffer_manager_free failed.", geometry_result_to_str(ret));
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

geometry_result_t textured_geometry_local_aabb_get(const textured_geometry_t* geometry_, aabb_3d_t* out_aabb_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_, ret, GEOMETRY_INVALID_ARGUMENT);
    if(NULL == geometry_->local_aabb) {
        ret = GEOMETRY_BAD_OPERATION;
        ERROR_MESSAGE("textured_geometry_local_aabb_get(%s) - Provided geometry_ has no aabb.", geometry_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_ = *geometry_->local_aabb;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

geometry_result_t textured_geometry_draw_range_get(const textured_geometry_t* geometry_, draw_range_t* out_vbo_range_, draw_range_t* out_ebo_range_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vbo_range_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_ebo_range_, ret, GEOMETRY_INVALID_ARGUMENT);

    *out_vbo_range_ = geometry_->vbo_range.draw_range;
    *out_ebo_range_ = geometry_->ebo_range.draw_range;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

bool textured_geometry_is_valid(const textured_geometry_t* geometry_) {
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
    if(!gpu_buffer_range_is_valid(&geometry_->ebo_range)) {
        return false;
    }
    if(NULL != geometry_->local_aabb && !aabb_3d_is_valid(geometry_->local_aabb)) {
        return false;
    }

    const draw_range_t* vbo_range = &geometry_->vbo_range.draw_range;
    const range_allocation_t* allocation_info = &geometry_->vbo_range.allocation_info;
    if(0 != (allocation_info->offset % sizeof(textured_vertex_t))) {
        return false;
    }
    if(vbo_range->first != (allocation_info->offset / sizeof(textured_vertex_t))) {
        return false;
    }
    if(vbo_range->count > (allocation_info->allocated_size / sizeof(textured_vertex_t))) {
        return false;
    }

    const draw_range_t* ebo_range = &geometry_->ebo_range.draw_range;
    const range_allocation_t* ebo_allocation_info = &geometry_->ebo_range.allocation_info;
    if(0 != (ebo_allocation_info->offset % sizeof(uint32_t))) {
        return false;
    }
    if(ebo_range->first != (ebo_allocation_info->offset / sizeof(uint32_t))) {
        return false;
    }
    if(ebo_range->count > (ebo_allocation_info->allocated_size / sizeof(uint32_t))) {
        return false;
    }
    if(0 != (ebo_range->count % 3)) {
        return false;
    }

    return true;
}
