// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/buffer_managers/linear_gpu_buffer_manager.h"

#include <stdbool.h>
#include <stddef.h>

#include "config/build_config.h"

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/gpu_allocators/linear_range_allocator/linear_range_allocator.h"
#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_gpu_buffer.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_err_utils.h"

struct linear_gpu_buffer_manager {
    renderer_backend_context_t* backend_context;
    linear_gpu_buffer_manager_config_t config;
    linear_range_allocator_t* linear_range_allocator;
    renderer_backend_gpu_buffer_t* gpu_buffer;            /**< 所有するRenderer Backend GPU Buffer */
};

buffer_manager_result_t linear_gpu_buffer_manager_create(renderer_backend_context_t* backend_context_, const linear_gpu_buffer_manager_config_t* config_, linear_gpu_buffer_manager_t** out_buffer_manager_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    linear_range_allocator_result_t ret_linear_range_allocator = LINEAR_RANGE_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    linear_gpu_buffer_manager_t* tmp_buffer_manager = NULL;
    linear_range_allocator_t* tmp_allocator = NULL;
    renderer_backend_gpu_buffer_t* tmp_buffer = NULL;

    bool buffer_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_buffer_manager_, ret, BUFFER_MANAGER_BAD_OPERATION);
    if(!linear_gpu_buffer_manager_config_is_valid(config_)) {
        ret = BUFFER_MANAGER_INVALID_ARGUMENT;
        ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - Provided config_ is not valid.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(linear_gpu_buffer_manager_t), GENERAL_ALLOCATOR_MEMORY_TAG_GPU_BUFFER, (void**)&tmp_buffer_manager);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = buffer_manager_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - general_allocator_allocate failed.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }

    ret_linear_range_allocator = linear_range_allocator_create(config_->gpu_buffer_size, &tmp_allocator);
    if(LINEAR_RANGE_ALLOCATOR_SUCCESS != ret_linear_range_allocator) {
        ret = buffer_manager_result_convert_linear_range_allocator(ret_linear_range_allocator);
        ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - linear_range_allocator_create failed.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_gpu_buffer_create(backend_context_, &tmp_buffer);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=renderer_backend_gpu_buffer_create_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_gpu_buffer_bind(backend_context_, tmp_buffer, GPU_BUFFER_TARGET_TRANSFER);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=renderer_backend_gpu_buffer_bind_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }
    buffer_bound = true;

    ret_renderer_backend = renderer_backend_gpu_buffer_load(backend_context_, config_->gpu_buffer_size, 0, config_->buffer_usage);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=renderer_backend_gpu_buffer_load_failed, buffer_size=%zu, buffer_usage=%d, renderer_result=%d", buffer_manager_result_to_str(ret), config_->gpu_buffer_size, (int)config_->buffer_usage, (int)ret_renderer_backend);
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_gpu_buffer_unbind(backend_context_, GPU_BUFFER_TARGET_TRANSFER);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - Failed to create GPU Buffer Manager. reason=renderer_backend_gpu_buffer_unbind_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }
    buffer_bound = false;

    tmp_buffer_manager->config = *config_;
    tmp_buffer_manager->backend_context = backend_context_;
    tmp_buffer_manager->linear_range_allocator = tmp_allocator;
    tmp_buffer_manager->gpu_buffer = tmp_buffer;

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!linear_gpu_buffer_manager_is_valid(tmp_buffer_manager)) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - Result validation failed for 'tmp_buffer_manager'.", buffer_manager_result_to_str(ret));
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
            ERROR_MESSAGE("linear_gpu_buffer_manager_create(%s) - Failed to rollback GPU Buffer Manager creation. reason=renderer_backend_gpu_buffer_unbind failed, original_result=%s, renderer_result=%d", buffer_manager_result_to_str(BUFFER_MANAGER_DATA_CORRUPTED), buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
            ret = BUFFER_MANAGER_DATA_CORRUPTED;
            return ret;
        }
    }
    if(NULL != tmp_buffer) {
        renderer_backend_gpu_buffer_destroy(backend_context_, &tmp_buffer);
    }
    if(NULL != tmp_allocator) {
        linear_range_allocator_destroy(&tmp_allocator);
    }
    if(NULL != tmp_buffer_manager) {
        general_allocator_free((void**)&tmp_buffer_manager, GENERAL_ALLOCATOR_MEMORY_TAG_GPU_BUFFER);
    }
    return ret;
}

void linear_gpu_buffer_manager_destroy(linear_gpu_buffer_manager_t** buffer_manager_) {
    if(NULL == buffer_manager_) {
        return;
    }
    if(NULL == *buffer_manager_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!linear_gpu_buffer_manager_is_valid(*buffer_manager_)) {
        ERROR_MESSAGE("linear_gpu_buffer_manager_destroy(%s) - Precondition validation failed for '*buffer_manager_'.", buffer_manager_result_to_str(BUFFER_MANAGER_DATA_CORRUPTED));
        return;
    }
#endif
    renderer_backend_gpu_buffer_destroy((*buffer_manager_)->backend_context, &(*buffer_manager_)->gpu_buffer);
    linear_range_allocator_destroy(&(*buffer_manager_)->linear_range_allocator);

    general_allocator_free((void**)buffer_manager_, GENERAL_ALLOCATOR_MEMORY_TAG_GPU_BUFFER);
}

buffer_manager_result_t linear_gpu_buffer_manager_write(linear_gpu_buffer_manager_t* buffer_manager_, size_t size_, const void* write_data_, size_t* out_offset_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    linear_range_allocator_result_t ret_linear_range_allocator = LINEAR_RANGE_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    size_t tmp_offset = 0;
    linear_range_allocator_rollback_point_t rollback_point = { 0 };

    bool allocate_success = false;
    bool buffer_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(write_data_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_offset_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);
    if(0 == size_) {
        ret = BUFFER_MANAGER_INVALID_ARGUMENT;
        ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - Provided size_ is not valid.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!linear_gpu_buffer_manager_is_valid(buffer_manager_)) {
        ret = BUFFER_MANAGER_DATA_CORRUPTED;
        ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - Precondition validation failed for 'buffer_manager_'.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!size_is_aligned(size_, buffer_manager_->config.base_align)) {
        ret = BUFFER_MANAGER_BAD_OPERATION;
        ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - Failed to write data. reason=write_size_misaligned, write_size=%zu, base_align=%zu", buffer_manager_result_to_str(ret), size_, buffer_manager_->config.base_align);
        goto cleanup;
    }

    ret_linear_range_allocator = linear_range_allocator_rollback_point_get(buffer_manager_->linear_range_allocator, &rollback_point);
    if(LINEAR_RANGE_ALLOCATOR_SUCCESS != ret_linear_range_allocator) {
        ret = buffer_manager_result_convert_linear_range_allocator(ret_linear_range_allocator);
        ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - linear_range_allocator_rollback_point_get failed.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
    ret_linear_range_allocator = linear_range_allocator_allocate(buffer_manager_->linear_range_allocator, size_, buffer_manager_->config.base_align, &tmp_offset);
    if(LINEAR_RANGE_ALLOCATOR_SUCCESS != ret_linear_range_allocator) {
        ret = buffer_manager_result_convert_linear_range_allocator(ret_linear_range_allocator);
        ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - Failed to write data.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
    allocate_success = true;

    ret_renderer_backend = renderer_backend_gpu_buffer_bind(buffer_manager_->backend_context, buffer_manager_->gpu_buffer, GPU_BUFFER_TARGET_TRANSFER);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - Failed to write data.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
    buffer_bound = true;

    ret_renderer_backend = renderer_backend_gpu_buffer_subload(buffer_manager_->backend_context, tmp_offset, size_, write_data_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - Failed to write data.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_gpu_buffer_unbind(buffer_manager_->backend_context, GPU_BUFFER_TARGET_TRANSFER);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - Failed to unbind gpu_buffer.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }
    buffer_bound = false;

    *out_offset_ = tmp_offset;

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    if(BUFFER_MANAGER_DATA_CORRUPTED == ret || BUFFER_MANAGER_SUCCESS == ret) {
        return ret;
    }
    if(allocate_success) {
        ret_linear_range_allocator = linear_range_allocator_rollback(buffer_manager_->linear_range_allocator, &rollback_point);
        if(LINEAR_RANGE_ALLOCATOR_SUCCESS != ret_linear_range_allocator) {
            ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - linear_range_allocator_rollback failed.", buffer_manager_result_to_str(BUFFER_MANAGER_DATA_CORRUPTED));
            ret = BUFFER_MANAGER_DATA_CORRUPTED;
            return ret;
        }
    }
    if(buffer_bound) {
        // backend_context_の内部状態破損がなければ成功するはず。失敗はDATA_CORRUPTEDとする
        ret_renderer_backend = renderer_backend_gpu_buffer_unbind(buffer_manager_->backend_context, GPU_BUFFER_TARGET_TRANSFER);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ERROR_MESSAGE("linear_gpu_buffer_manager_write(%s) - rollback failed.", buffer_manager_result_to_str(BUFFER_MANAGER_DATA_CORRUPTED));
            ret = BUFFER_MANAGER_DATA_CORRUPTED;
            return ret;
        }
    }

    return ret;
}

buffer_manager_result_t linear_gpu_buffer_manager_reset(linear_gpu_buffer_manager_t* buffer_manager_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    linear_range_allocator_result_t ret_linear_range_allocator = LINEAR_RANGE_ALLOCATOR_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);

    ret_linear_range_allocator = linear_range_allocator_reset(buffer_manager_->linear_range_allocator);
    if(LINEAR_RANGE_ALLOCATOR_SUCCESS != ret_linear_range_allocator) {
        ret = buffer_manager_result_convert_linear_range_allocator(ret_linear_range_allocator);
        ERROR_MESSAGE("linear_gpu_buffer_manager_reset(%s) - linear_range_allocator_reset failed.", buffer_manager_result_to_str(ret));
        goto cleanup;
    }

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    return ret;
}

buffer_manager_result_t linear_gpu_buffer_manager_bind(linear_gpu_buffer_manager_t* buffer_manager_, gpu_buffer_target_t target_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_gpu_buffer_bind(buffer_manager_->backend_context, buffer_manager_->gpu_buffer, target_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_bind(%s) - Failed to bind buffer. reason=renderer_backend_gpu_buffer_bind_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    return ret;
}

buffer_manager_result_t linear_gpu_buffer_manager_unbind(const linear_gpu_buffer_manager_t* buffer_manager_, gpu_buffer_target_t target_) {
    buffer_manager_result_t ret = BUFFER_MANAGER_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(buffer_manager_, ret, BUFFER_MANAGER_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_gpu_buffer_unbind(buffer_manager_->backend_context, target_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = buffer_manager_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("linear_gpu_buffer_manager_unbind(%s) - Failed to unbind buffer. reason=renderer_backend_gpu_buffer_unbind_failed, renderer_result=%d", buffer_manager_result_to_str(ret), (int)ret_renderer_backend);
        goto cleanup;
    }

    ret = BUFFER_MANAGER_SUCCESS;

cleanup:
    return ret;
}

bool linear_gpu_buffer_manager_config_is_valid(const linear_gpu_buffer_manager_config_t* config_) {
    if(NULL == config_) {
        return false;
    }
    if(0 == config_->gpu_buffer_size) {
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

bool linear_gpu_buffer_manager_is_valid(const linear_gpu_buffer_manager_t* buffer_manager_) {
    linear_range_allocator_status_t status = { 0 };

    if(NULL == buffer_manager_) {
        return false;
    }
#if ENABLE_VALID_DEEP == 1
    if(!general_allocator_ptr_is_allocated(buffer_manager_)) {
        return false;
    }
#endif

    if(NULL == buffer_manager_->backend_context) {
        return false;
    }

    if(NULL == buffer_manager_->linear_range_allocator || NULL == buffer_manager_->gpu_buffer) {
        return false;
    }

    if(!linear_gpu_buffer_manager_config_is_valid(&buffer_manager_->config)) {
        return false;
    }

    // Owned ResourceのCanonical Validity
    if(!linear_range_allocator_is_valid(buffer_manager_->linear_range_allocator)) {
        return false;
    }

    if(!renderer_backend_gpu_buffer_is_valid(buffer_manager_->backend_context, buffer_manager_->gpu_buffer)) {
        return false;
    }

    // ConfigとLinear Range Allocatorの整合性
    linear_range_allocator_status_get(buffer_manager_->linear_range_allocator, &status);
    if(buffer_manager_->config.gpu_buffer_size != status.memory_pool_size) {
        return false;
    }

    return true;
}

bool linear_gpu_buffer_manager_is_in_range(const linear_gpu_buffer_manager_t* buffer_manager_, size_t offset_, size_t size_) {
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

void linear_gpu_buffer_manager_status_get(const linear_gpu_buffer_manager_t* buffer_manager_, linear_gpu_buffer_manager_status_t* out_status_) {
    linear_range_allocator_status_t status = { 0 };

    if(NULL == buffer_manager_ || NULL == out_status_) {
        return;
    }

    linear_range_allocator_status_get(buffer_manager_->linear_range_allocator, &status);

    out_status_->gpu_buffer_size = buffer_manager_->config.gpu_buffer_size;
    out_status_->used_size = status.used_size;
    out_status_->free_size = status.free_size;
    out_status_->base_align = buffer_manager_->config.base_align;
    out_status_->buffer_usage = buffer_manager_->config.buffer_usage;
}
