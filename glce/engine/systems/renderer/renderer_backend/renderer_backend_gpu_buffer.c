// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_backend/renderer_backend_gpu_buffer.h"

#include <stddef.h>
#include <stdbool.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/core/renderer_backend_err_utils.h"
#include "engine/systems/renderer/renderer_backend/internal/renderer_backend_context_internal.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_context.h"
#include "engine/systems/renderer/renderer_backend/vtables/renderer_backend_gpu_buffer_vtable.h"

renderer_backend_result_t renderer_backend_gpu_buffer_create(renderer_backend_context_t* backend_context_, renderer_backend_gpu_buffer_t** out_gpu_buffer_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_gpu_buffer_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_gpu_buffer_, ret, RENDERER_BACKEND_BAD_OPERATION);
    if(NULL == backend_context_->gpu_buffer_vtable) {
        ret = RENDERER_BACKEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_backend_gpu_buffer_create(%s) - Provided backend_context_ is corrupted.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret = backend_context_->gpu_buffer_vtable->gpu_buffer_create(out_gpu_buffer_);
    if(RENDERER_BACKEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_backend_gpu_buffer_create(%s) - Failed to create gpu_buffer.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

cleanup:
    return ret;
}

void renderer_backend_gpu_buffer_destroy(renderer_backend_context_t* backend_context_, renderer_backend_gpu_buffer_t** gpu_buffer_) {
    if(NULL == backend_context_ || NULL == backend_context_->gpu_buffer_vtable) {
        return;
    }
    // NOTE: gpu_buffer_のNULLチェックは下位に任せる
    backend_context_->gpu_buffer_vtable->gpu_buffer_destroy(gpu_buffer_);
}

renderer_backend_result_t renderer_backend_gpu_buffer_bind(const renderer_backend_context_t* backend_context_, const renderer_backend_gpu_buffer_t* gpu_buffer_, gpu_buffer_target_t target_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(gpu_buffer_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(NULL == backend_context_->gpu_buffer_vtable) {
        ret = RENDERER_BACKEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_backend_gpu_buffer_bind(%s) - Provided backend_context_ is corrupted.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret = backend_context_->gpu_buffer_vtable->gpu_buffer_bind(gpu_buffer_, target_);
    if(RENDERER_BACKEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_backend_gpu_buffer_bind(%s) - Failed to bind gpu_buffer.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

cleanup:
    return ret;
}

renderer_backend_result_t renderer_backend_gpu_buffer_unbind(const renderer_backend_context_t* backend_context_, gpu_buffer_target_t target_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(NULL == backend_context_->gpu_buffer_vtable) {
        ret = RENDERER_BACKEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_backend_gpu_buffer_unbind(%s) - Provided backend_context_ is corrupted.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret = backend_context_->gpu_buffer_vtable->gpu_buffer_unbind(target_);
    if(RENDERER_BACKEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_backend_gpu_buffer_unbind(%s) - Failed to unbind gpu_buffer.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

cleanup:
    return ret;
}

renderer_backend_result_t renderer_backend_gpu_buffer_load(const renderer_backend_context_t* backend_context_, size_t load_size_, const void* load_data_, buffer_usage_t usage_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(NULL == backend_context_->gpu_buffer_vtable) {
        ret = RENDERER_BACKEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_backend_gpu_buffer_load(%s) - Provided backend_context_ is corrupted.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret = backend_context_->gpu_buffer_vtable->gpu_buffer_load(load_size_, load_data_, usage_);
    if(RENDERER_BACKEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_backend_gpu_buffer_load(%s) - Failed to initialize GPU buffer storage.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

cleanup:
    return ret;
}

renderer_backend_result_t renderer_backend_gpu_buffer_subload(const renderer_backend_context_t* backend_context_, size_t offset_, size_t size_, const void* load_data_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(load_data_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(0 == size_) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_backend_gpu_buffer_subload(%s) - Provided size_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(NULL == backend_context_->gpu_buffer_vtable) {
        ret = RENDERER_BACKEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_backend_gpu_buffer_subload(%s) - Provided backend_context_ is corrupted.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret = backend_context_->gpu_buffer_vtable->gpu_buffer_subload(offset_, size_, load_data_);
    if(RENDERER_BACKEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_backend_gpu_buffer_subload(%s) - Failed to update GPU buffer data.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

cleanup:
    return ret;
}

bool renderer_backend_gpu_buffer_is_valid(const renderer_backend_context_t* backend_context_, const renderer_backend_gpu_buffer_t* gpu_buffer_) {
    if(NULL == gpu_buffer_) {
        return false;
    }
    if(!renderer_backend_is_valid(backend_context_)) {
        return false;
    }
    if(!backend_context_->gpu_buffer_vtable->gpu_buffer_is_valid(gpu_buffer_)) {
        return false;
    }
    return true;
}
