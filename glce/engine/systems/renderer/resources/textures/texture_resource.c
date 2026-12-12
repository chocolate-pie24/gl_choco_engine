// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/textures/texture_resource.h"

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "engine/base/intmath.h"
#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_texture.h"

#include "engine/systems/renderer/resources/textures/core/texture_err_utils.h"

struct texture_resource {
    renderer_backend_texture_t* backend_texture;        /**< Owned */
    const renderer_backend_context_t* backend_context;  /**< Borrowed */
};

texture_result_t texture_resource_create(
    const renderer_backend_context_t* backend_context_,
    const texture_gpu_config_t* config_,
    int32_t width_,
    int32_t height_,
    const uint8_t* pixels_,
    texture_resource_t** out_texture_resource_) {

    texture_result_t ret = TEXTURE_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    texture_resource_t* tmp_texture_resource = NULL;
    renderer_backend_texture_t* tmp_backend_texture = NULL;

    const int32_t upload_unit_index = 0;    // Texture Upload時のunit indexは0で固定する
    bool texture_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, TEXTURE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, TEXTURE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_resource_, ret, TEXTURE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_texture_resource_, ret, TEXTURE_BAD_OPERATION);
    IF_ARG_NULL_GOTO_CLEANUP(pixels_, ret, TEXTURE_INVALID_ARGUMENT);

    ret_general_allocator = general_allocator_allocate(sizeof(texture_resource_t), GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_texture_resource);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = texture_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("texture_resource_create(%s) - general_allocator_allocate failed.", texture_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_texture_create(backend_context_, config_, &tmp_backend_texture);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = texture_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("texture_resource_create(%s) - renderer_backend_texture_create failed.", texture_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_texture_bind(backend_context_, tmp_backend_texture, upload_unit_index);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = texture_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("texture_resource_create(%s) - renderer_backend_texture_bind failed.", texture_result_to_str(ret));
        goto cleanup;
    }
    texture_bound = true;

    ret_renderer_backend = renderer_backend_texture_pixel_upload(backend_context_, tmp_backend_texture, width_, height_, pixels_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = texture_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("texture_resource_create(%s) - renderer_backend_texture_pixel_upload failed.", texture_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_texture_unbind(backend_context_, tmp_backend_texture, upload_unit_index);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = texture_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("texture_resource_create(%s) - renderer_backend_texture_unbind failed.", texture_result_to_str(ret));
        goto cleanup;
    }
    texture_bound = false;

    tmp_texture_resource->backend_context = backend_context_;
    tmp_texture_resource->backend_texture = tmp_backend_texture;

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_resource_is_valid(tmp_texture_resource)) {
        ret = TEXTURE_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_resource_create(%s) - Postcondition validation failed for 'tmp_texture_resource'.", texture_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_texture_resource_ = tmp_texture_resource;
    tmp_texture_resource = NULL;
    tmp_backend_texture = NULL;

    ret = TEXTURE_SUCCESS;

cleanup:
    if(TEXTURE_DATA_CORRUPTED == ret || TEXTURE_SUCCESS == ret) {
        return ret;
    }
    if(texture_bound) {
        ret_renderer_backend = renderer_backend_texture_unbind(backend_context_, tmp_backend_texture, upload_unit_index);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ERROR_MESSAGE("texture_resource_create(%s) - renderer_backend_texture_unbind failed.", texture_result_to_str(TEXTURE_DATA_CORRUPTED));
            ret = TEXTURE_DATA_CORRUPTED;
            return ret;
        }
    }
    if(NULL != backend_context_ && NULL != tmp_backend_texture) {
        renderer_backend_texture_destroy(backend_context_, &tmp_backend_texture);
    }
    if(NULL != tmp_texture_resource) {
        general_allocator_free((void**)&tmp_texture_resource, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        tmp_texture_resource = NULL;
    }
    return ret;
}

void texture_resource_destroy(texture_resource_t** texture_resource_) {
    if(NULL == texture_resource_) {
        return;
    }
    if(NULL == *texture_resource_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_resource_is_valid(*texture_resource_)) {
        ERROR_MESSAGE("texture_resource_destroy(%s) - Provided texture_resource_ is corrupted.", texture_result_to_str(TEXTURE_DATA_CORRUPTED));
        return;
    }
#endif
    renderer_backend_texture_destroy((*texture_resource_)->backend_context, &(*texture_resource_)->backend_texture);
    general_allocator_free((void**)texture_resource_, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
    *texture_resource_ = NULL;
}

texture_result_t texture_resource_bind(const texture_resource_t* texture_resource_, int32_t texture_unit_index_) {
    texture_result_t ret = TEXTURE_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(texture_resource_, ret, TEXTURE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_resource_is_valid(texture_resource_)) {
        ret = TEXTURE_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_resource_bind(%s) - provided texture_resource_ is corrupted.", texture_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_renderer_backend = renderer_backend_texture_bind(texture_resource_->backend_context, texture_resource_->backend_texture, texture_unit_index_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = texture_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("texture_resource_bind(%s) - renderer_backend_texture_bind failed.", texture_result_to_str(ret));
        goto cleanup;
    }

    ret = TEXTURE_SUCCESS;

cleanup:
    return ret;
}

texture_result_t texture_resource_unbind(const texture_resource_t* texture_resource_, int32_t texture_unit_index_) {
    texture_result_t ret = TEXTURE_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(texture_resource_, ret, TEXTURE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_resource_is_valid(texture_resource_)) {
        ret = TEXTURE_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_resource_unbind(%s) - provided texture_resource_ is corrupted.", texture_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_renderer_backend = renderer_backend_texture_unbind(texture_resource_->backend_context, texture_resource_->backend_texture, texture_unit_index_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = texture_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("texture_resource_unbind(%s) - renderer_backend_texture_unbind failed.", texture_result_to_str(ret));
        goto cleanup;
    }

    ret = TEXTURE_SUCCESS;

cleanup:
    return ret;
}

bool texture_resource_is_valid(const texture_resource_t* texture_resource_) {
    if(NULL == texture_resource_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(texture_resource_)) {
        return false;
    }
    if(NULL == texture_resource_->backend_context) {
        return false;
    }
    if(NULL == texture_resource_->backend_texture) {
        return false;
    }
    if(!renderer_backend_texture_is_valid(texture_resource_->backend_context, texture_resource_->backend_texture)) {
        return false;
    }
    return true;
}

bool texture_pixel_layout_is_valid(texture_pixel_layout_t layout_) {
    size_t tmp_size = 0;

    return TEXTURE_SUCCESS == texture_pixel_layout_data_size_calculate(layout_, &tmp_size);
}

texture_result_t texture_pixel_layout_data_size_calculate(texture_pixel_layout_t layout_, size_t* out_pixel_data_size_) {
    texture_result_t ret = TEXTURE_INVALID_ARGUMENT;

    size_t tmp_size = 0;

    IF_ARG_NULL_GOTO_CLEANUP(out_pixel_data_size_, ret, TEXTURE_INVALID_ARGUMENT);
    if(1 != layout_.channel_count && 3 != layout_.channel_count && 4 != layout_.channel_count) {
        ret = TEXTURE_INVALID_ARGUMENT;
        goto cleanup;
    }
    if(0 >= layout_.width || 0 >= layout_.height) {
        ret = TEXTURE_INVALID_ARGUMENT;
        goto cleanup;
    }
    if(!size_mul_checked((size_t)layout_.width, (size_t)layout_.height, &tmp_size)) {
        ret = TEXTURE_OVERFLOW;
        goto cleanup;
    }
    if(!size_mul_checked((size_t)layout_.channel_count, tmp_size, &tmp_size)) {
        ret = TEXTURE_OVERFLOW;
        goto cleanup;
    }

    *out_pixel_data_size_ = tmp_size;

    ret = TEXTURE_SUCCESS;

cleanup:
    return ret;
}
