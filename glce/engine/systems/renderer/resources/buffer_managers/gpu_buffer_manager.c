// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>  // for fprintf

#include "config/build_config.h"

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/gpu_allocators/range_allocator/range_allocator.h"
#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_gpu_buffer.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_err_utils.h"

struct gpu_buffer_manager {
    renderer_backend_context_t* backend_context;
    gpu_buffer_manager_config_t config;         /**< GPU Buffer Manager生成時にコピーした設定 */
    range_allocator_t* range_allocator;         /**< GPU Buffer内の論理rangeを管理するRange Allocator */
    renderer_backend_gpu_buffer_t* gpu_buffer;  /**< 所有するRenderer Backend GPU Buffer */
};

static void status_print(const gpu_buffer_manager_status_t* status_);

buffer_manager_result_t gpu_buffer_manager_create(renderer_backend_context_t* backend_context_, const gpu_buffer_manager_config_t* config_, gpu_buffer_manager_t** out_buffer_manager_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    range_allocator_result_t ret_range_allocator = RANGE_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    gpu_buffer_manager_t* tmp_buffer_manager = NULL;
    range_allocator_t* tmp_allocator = NULL;
    renderer_backend_gpu_buffer_t* tmp_buffer = NULL;

    bool buffer_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_buffer_manager_, ret, BUFFER_MANAGER_BAD_OPERATION);
    if(!gpu_buffer_manager_config_is_valid(config_)) {
        ret = BUFFER_MANAGER_INVALID_ARGUMENT;
        ERROR_MESSAGE("gpu_buffer_manager_create(%s) - Provided config_ is not valid.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(gpu_buffer_manager_t), GENERAL_ALLOCATOR_MEMORY_TAG_GPU_BUFFER, (void**)&tmp_buffer_manager);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = buffer_manager_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("gpu_buffer_manager_create(%s) - general_allocator_allocate failed.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }

    ret_range_allocator = range_allocator_create(config_->gpu_buffer_size, config_->max_allocation_count, config_->base_align, &tmp_allocator);
    if(RANGE_ALLOCATOR_SUCCESS != ret_range_allocator) {
        ret = buffer_manager_result_convert_range_allocator(ret_range_allocator);
        ERROR_MESSAGE("gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=range_allocator_create_failed, gpu_buffer_size=%zu, max_allocation_count=%zu, base_align=%zu, range_allocator_result=%d", buffer_manager_result_to_str(ret), config_->gpu_buffer_size, config_->max_allocation_count, config_->base_align, (int)ret_range_allocator);
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_gpu_buffer_create(backend_context_, &tmp_buffer);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=renderer_backend_gpu_buffer_create_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_gpu_buffer_bind(backend_context_, tmp_buffer, GPU_BUFFER_TARGET_TRANSFER);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=renderer_backend_gpu_buffer_bind_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }
    buffer_bound = true;

    ret_renderer_backend = renderer_backend_gpu_buffer_load(backend_context_, config_->gpu_buffer_size, 0, config_->buffer_usage);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=renderer_backend_gpu_buffer_load_failed, gpu_buffer_size=%zu, buffer_usage=%d, renderer_result=%d", buffer_manager_result_to_str(ret), config_->gpu_buffer_size, (int)config_->buffer_usage, (int)ret_renderer_backend);
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_gpu_buffer_unbind(backend_context_, GPU_BUFFER_TARGET_TRANSFER);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=renderer_backend_gpu_buffer_unbind_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }
    buffer_bound = false;

    tmp_buffer_manager->config = *config_;
    tmp_buffer_manager->range_allocator = tmp_allocator;
    tmp_buffer_manager->gpu_buffer = tmp_buffer;
    tmp_buffer_manager->backend_context = backend_context_;

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!gpu_buffer_manager_is_valid(tmp_buffer_manager)) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("gpu_buffer_manager_create(%s) - Result validation failed for 'tmp_buffer_manager'.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_buffer_manager_ = tmp_buffer_manager;
    tmp_buffer_manager = NULL;
    tmp_allocator = NULL;
    tmp_buffer = NULL;

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    if(BUFFER_MANAGER_DATA_CORRUPTED == ret || BUFFER_MANAGER_SUCCESS == ret) {
        return ret;
    }
    if(buffer_bound) {
        ret_renderer_backend = renderer_backend_gpu_buffer_unbind(backend_context_, GPU_BUFFER_TARGET_TRANSFER);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ERROR_MESSAGE("gpu_buffer_manager_create(%s) - Failed to rollback GPU Buffer Manager creation. reason=renderer_backend_gpu_buffer_unbind_failed, original_result=%s, renderer_result=%d", buffer_manager_result_to_str(BUFFER_MANAGER_DATA_CORRUPTED), buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
            ret = BUFFER_MANAGER_DATA_CORRUPTED;
            return ret;
        }
    }
    if(NULL != tmp_buffer) {
        renderer_backend_gpu_buffer_destroy(backend_context_, &tmp_buffer);
    }
    if(NULL != tmp_allocator) {
        range_allocator_destroy(&tmp_allocator);
    }
    if(NULL != tmp_buffer_manager) {
        general_allocator_free((void**)&tmp_buffer_manager, GENERAL_ALLOCATOR_MEMORY_TAG_GPU_BUFFER);
    }
    return ret;
}

void gpu_buffer_manager_destroy(gpu_buffer_manager_t** buffer_manager_) {
    if(NULL == buffer_manager_) {
        return;
    }
    if(NULL == *buffer_manager_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!gpu_buffer_manager_is_valid(*buffer_manager_)) {
        ERROR_MESSAGE("gpu_buffer_manager_destroy(%s) - Precondition validation failed for '*buffer_manager_'.", buffer_manager_result_to_str(BUFFER_MANAGER_DATA_CORRUPTED));
        return;
    }
#endif
    renderer_backend_gpu_buffer_destroy((*buffer_manager_)->backend_context, &(*buffer_manager_)->gpu_buffer);
    range_allocator_destroy(&(*buffer_manager_)->range_allocator);

    general_allocator_free((void**)buffer_manager_, GENERAL_ALLOCATOR_MEMORY_TAG_GPU_BUFFER);
}

buffer_manager_result_t gpu_buffer_manager_write(gpu_buffer_manager_t* buffer_manager_, size_t size_, const void* write_data_, range_allocation_t* out_allocation_handle_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    range_allocator_result_t ret_range_allocator = RANGE_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    range_allocation_t tmp_allocation = { 0 };

    bool allocate_success = false;
    bool buffer_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(write_data_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_allocation_handle_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    if(0 == size_) {
        ret = BUFFER_MANAGER_INVALID_ARGUMENT;
        ERROR_MESSAGE("gpu_buffer_manager_write(%s) - Provided size_ is not valid.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!gpu_buffer_manager_is_valid(buffer_manager_)) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("gpu_buffer_manager_write(%s) - Precondition validation failed for 'buffer_manager_'.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#endif

    if(!size_is_aligned(size_, buffer_manager_->config.base_align)) {
        ret = BUFFER_MANAGER_BAD_OPERATION;
        ERROR_MESSAGE("gpu_buffer_manager_write(%s) - Failed to write data. reason=write_size_misaligned, write_size=%zu, base_align=%zu", buffer_manager_result_to_str(ret), size_, buffer_manager_->config.base_align);
        goto cleanup;
    }

    ret_range_allocator = range_allocator_allocate(buffer_manager_->range_allocator, size_, buffer_manager_->config.base_align, &tmp_allocation);
    if(RANGE_ALLOCATOR_SUCCESS != ret_range_allocator) {
        ret = buffer_manager_result_convert_range_allocator(ret_range_allocator);
        ERROR_MESSAGE("gpu_buffer_manager_write(%s) - Failed to write data. reason=range_allocator_allocate_failed, write_size=%zu, base_align=%zu, range_allocator_result=%d", buffer_manager_result_to_str(ret), size_, buffer_manager_->config.base_align, (int)ret_range_allocator);
        goto cleanup;
    }
    allocate_success = true;

    ret_renderer_backend = renderer_backend_gpu_buffer_bind(buffer_manager_->backend_context, buffer_manager_->gpu_buffer, GPU_BUFFER_TARGET_TRANSFER);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_write(%s) - Failed to write data. reason=renderer_backend_gpu_buffer_bind_failed, allocation_offset=%zu, allocation_size=%zu, renderer_result=%d", buffer_manager_result_to_str(ret), tmp_allocation.offset, tmp_allocation.allocated_size, (int)ret_renderer_backend);
        goto cleanup;
    }
    buffer_bound = true;

    ret_renderer_backend = renderer_backend_gpu_buffer_subload(buffer_manager_->backend_context, tmp_allocation.offset, size_, write_data_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_write(%s) - Failed to write data. reason=renderer_backend_gpu_buffer_subload_failed, write_offset=%zu, write_size=%zu, renderer_result=%d", buffer_manager_result_to_str(ret), tmp_allocation.offset, size_, (int)ret_renderer_backend);
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_gpu_buffer_unbind(buffer_manager_->backend_context, GPU_BUFFER_TARGET_TRANSFER);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_write(%s) - Failed to write data. reason=renderer_backend_gpu_buffer_unbind_failed, allocation_offset=%zu, allocation_size=%zu, renderer_result=%d", buffer_manager_result_to_str(ret), tmp_allocation.offset, tmp_allocation.allocated_size, (int)ret_renderer_backend);
        goto cleanup;
    }
    buffer_bound = false;

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!gpu_buffer_manager_is_valid(buffer_manager_)) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("gpu_buffer_manager_write(%s) - Postcondition validation failed for 'buffer_manager_'.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_allocation_handle_ = tmp_allocation;

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    if(BUFFER_MANAGER_DATA_CORRUPTED == ret || BUFFER_MANAGER_SUCCESS == ret) {
        return ret;
    }
    if(allocate_success) {
        // range_allocatorの内部状態破損がなければ成功するはず。失敗はDATA_CORRUPTEDとする
        ret_range_allocator = range_allocator_free(buffer_manager_->range_allocator, &tmp_allocation);
        if(RANGE_ALLOCATOR_SUCCESS != ret_range_allocator) {
            ERROR_MESSAGE("gpu_buffer_manager_write(%s) - rollback failed. reason=range_allocator_free_failed, original_result=%s, allocation_offset=%zu, allocation_size=%zu, range_allocator_result=%d", buffer_manager_result_to_str(BUFFER_MANAGER_DATA_CORRUPTED), buffer_manager_result_to_str(ret), tmp_allocation.offset, tmp_allocation.allocated_size, (int)ret_range_allocator);
            ret = BUFFER_MANAGER_DATA_CORRUPTED;
            return ret;
        }
    }
    if(buffer_bound) {
        // backend_context_の内部状態破損がなければ成功するはず。失敗はDATA_CORRUPTEDとする
        ret_renderer_backend = renderer_backend_gpu_buffer_unbind(buffer_manager_->backend_context, GPU_BUFFER_TARGET_TRANSFER);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ERROR_MESSAGE("gpu_buffer_manager_write(%s) - rollback failed. reason=renderer_backend_gpu_buffer_unbind_failed, previous_result=%s, allocation_offset=%zu, allocation_size=%zu, renderer_result=%d", buffer_manager_result_to_str(BUFFER_MANAGER_DATA_CORRUPTED), buffer_manager_result_to_str(ret), tmp_allocation.offset, tmp_allocation.allocated_size, (int)ret_renderer_backend);
            ret = BUFFER_MANAGER_DATA_CORRUPTED;
            return ret;
        }
    }

    return ret;
}

buffer_manager_result_t gpu_buffer_manager_free(gpu_buffer_manager_t* buffer_manager_, const range_allocation_t* allocation_handle_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    range_allocator_result_t ret_range_allocator = RANGE_ALLOCATOR_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(allocation_handle_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    if(!range_allocation_is_valid(allocation_handle_)) {    // NOTE: O(1)なのと、API誤用がありうるため全ビルドで実行
        ret = BUFFER_MANAGER_INVALID_ARGUMENT;
        ERROR_MESSAGE("gpu_buffer_manager_free(%s) - Provided allocation_handle_ is not valid.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!gpu_buffer_manager_is_valid(buffer_manager_)) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("gpu_buffer_manager_free(%s) - Precondition validation failed for 'buffer_manager_'.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#endif

    // NOTE:
    // - range_allocatorの内部データ不整合: DATA_CORRUPTED
    // - buffer_manager_とallocation_handle_の不整合: BAD_OPERATION
    ret_range_allocator = range_allocator_free(buffer_manager_->range_allocator, allocation_handle_);
    if(RANGE_ALLOCATOR_SUCCESS != ret_range_allocator) {
        ret = buffer_manager_result_convert_range_allocator(ret_range_allocator);
        ERROR_MESSAGE("gpu_buffer_manager_free(%s) - Failed to free allocation. reason=range_allocator_free_failed, allocation_offset=%zu, allocation_size=%zu, range_allocator_result=%d", buffer_manager_result_to_str(ret), allocation_handle_->offset, allocation_handle_->allocated_size, (int)ret_range_allocator);
        goto cleanup;
    }

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!gpu_buffer_manager_is_valid(buffer_manager_)) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("gpu_buffer_manager_free(%s) - Postcondition validation failed for 'buffer_manager_'.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    return ret;
}

buffer_manager_result_t gpu_buffer_manager_bind(gpu_buffer_manager_t* buffer_manager_, gpu_buffer_target_t target_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(NULL == buffer_manager_->backend_context || NULL == buffer_manager_->gpu_buffer) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("gpu_buffer_manager_bind(%s) - Provided buffer_manager_ is corrupted.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_renderer_backend = renderer_backend_gpu_buffer_bind(buffer_manager_->backend_context, buffer_manager_->gpu_buffer, target_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_bind(%s) - Failed to bind buffer. reason=renderer_backend_gpu_buffer_bind_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    return ret;
}

buffer_manager_result_t gpu_buffer_manager_unbind(const gpu_buffer_manager_t* buffer_manager_, gpu_buffer_target_t target_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(NULL == buffer_manager_->backend_context) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("gpu_buffer_manager_unbind(%s) - Provided buffer_manager_ is corrupted.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_renderer_backend = renderer_backend_gpu_buffer_unbind(buffer_manager_->backend_context, target_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("gpu_buffer_manager_unbind(%s) - Failed to unbind buffer. reason=renderer_backend_gpu_buffer_unbind_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    return ret;
}

bool gpu_buffer_manager_config_is_valid(const gpu_buffer_manager_config_t* config_) {
    if(NULL == config_) {
        return false;
    }
    if(0 == config_->gpu_buffer_size) {
        return false;
    }
    if(0 == config_->max_allocation_count) {
        return false;
    }
    if(0 == config_->base_align) {
        return false;
    }
    if(!buffer_usage_is_valid(config_->buffer_usage)) {
        return false;
    }
    return true;
}

bool gpu_buffer_manager_is_valid(const gpu_buffer_manager_t* buffer_manager_) {
#if ENABLE_VALID_DEEP == 1
    range_allocator_status_t status = { 0 };
#endif

    if(NULL == buffer_manager_) {
        return false;
    }

    if(NULL == buffer_manager_->backend_context) {
        return false;
    }

    if(NULL == buffer_manager_->range_allocator || NULL == buffer_manager_->gpu_buffer) {
        return false;
    }

    if(!gpu_buffer_manager_config_is_valid(&buffer_manager_->config)) {
        return false;
    }

    // Owned ResourceのAllocation Validity
    if(!general_allocator_ptr_is_allocated(buffer_manager_->range_allocator)) {
        return false;
    }

    if(!general_allocator_ptr_is_allocated(buffer_manager_->gpu_buffer)) {
        return false;
    }

    // Owned ResourceのCanonical Validity
    if(!range_allocator_is_valid(buffer_manager_->range_allocator)) {
        return false;
    }

    if(!renderer_backend_gpu_buffer_is_valid(buffer_manager_->backend_context, buffer_manager_->gpu_buffer)) {
        return false;
    }

    // ConfigとRange Allocatorの整合性
    // range_allocator_status_getはO(n)であるため、ENABLE_VALID_DEEPのみで使用する
#if ENABLE_VALID_DEEP == 1
    range_allocator_status_get(buffer_manager_->range_allocator, &status);
    if(buffer_manager_->config.gpu_buffer_size != status.memory_pool_size) {
        return false;
    }
    if(buffer_manager_->config.max_allocation_count != status.max_allocation_count) {
        return false;
    }
    if(buffer_manager_->config.base_align != status.base_align) {
        return false;
    }
#endif

    return true;
}

void gpu_buffer_manager_status_get(const gpu_buffer_manager_t* buffer_manager_, gpu_buffer_manager_status_t* out_status_) {
    range_allocator_status_t status = { 0 };

    if(NULL == buffer_manager_ || NULL == out_status_) {
        return;
    }

    range_allocator_status_get(buffer_manager_->range_allocator, &status);

    out_status_->gpu_buffer_size = buffer_manager_->config.gpu_buffer_size;
    out_status_->allocated_size = status.total_allocated_size;
    out_status_->free_size = status.total_free_size;
    out_status_->base_align = buffer_manager_->config.base_align;
    out_status_->buffer_usage = buffer_manager_->config.buffer_usage;
    out_status_->allocation_count = status.allocation_count;
    out_status_->max_allocation_count = buffer_manager_->config.max_allocation_count;
    out_status_->free_block_count = status.free_block_count;
    out_status_->largest_free_block_size = status.largest_free_block_size;
    out_status_->max_allocatable_size = status.max_allocatable_size;
}

void gpu_buffer_manager_status_print(const gpu_buffer_manager_status_t* status_) {
    if(NULL == status_) {
        return;
    }

    flockfile(stdout);
    fprintf(stdout, "\033[1;35m[GPU BUFFER MANAGER STATUS]\n");

    status_print(status_);

    fprintf(stdout, "\033[0m");
    funlockfile(stdout);
}

void gpu_buffer_manager_validation_report(const gpu_buffer_manager_t* buffer_manager_) {
    gpu_buffer_manager_status_t status = { 0 };
    bool valid = false;

    if(NULL == buffer_manager_) {
        return;
    }

    valid = gpu_buffer_manager_is_valid(buffer_manager_);

    flockfile(stdout);
    fprintf(stdout, "\033[1;35m[GPU BUFFER MANAGER VALIDATION REPORT]\n");
    fprintf(stdout, "  gpu_buffer_manager_is_valid = %s\n", valid ? "true" : "false");

    if(valid) {
        gpu_buffer_manager_status_get(buffer_manager_, &status);
        status_print(&status);
    }

    fprintf(stdout, "\033[0m");
    funlockfile(stdout);

    if(valid) {
        range_allocator_validation_report(buffer_manager_->range_allocator);
    }
}

bool gpu_buffer_manager_is_in_range(const gpu_buffer_manager_t* buffer_manager_, size_t offset_, size_t size_) {
    if(NULL == buffer_manager_) {
        return false;
    }
    if(0 == size_) {
        return false;
    }
    if(buffer_manager_->config.gpu_buffer_size < offset_) {
        return false;
    }
    if(buffer_manager_->config.gpu_buffer_size - offset_ < size_) {
        return false;
    }

    return true;
}

static void status_print(const gpu_buffer_manager_status_t* status_) {
    if(NULL == status_) {
        return;
    }

    fprintf(stdout, "  gpu_buffer_size = %zu\n", status_->gpu_buffer_size);
    fprintf(stdout, "  allocated_size = %zu\n", status_->allocated_size);
    fprintf(stdout, "  free_size = %zu\n", status_->free_size);
    fprintf(stdout, "  base_align = %zu\n", status_->base_align);
    fprintf(stdout, "  buffer_usage = %s\n", BUFFER_USAGE_STATIC == status_->buffer_usage ? "STATIC" : "DYNAMIC");
    fprintf(stdout, "  allocation_count = %zu\n", status_->allocation_count);
    fprintf(stdout, "  max_allocation_count = %zu\n", status_->max_allocation_count);
    fprintf(stdout, "  free_block_count = %zu\n", status_->free_block_count);
    fprintf(stdout, "  largest_free_block_size = %zu\n", status_->largest_free_block_size);
    fprintf(stdout, "  max_allocatable_size = %zu\n", status_->max_allocatable_size);
}
