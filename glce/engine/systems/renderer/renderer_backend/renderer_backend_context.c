// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_backend/renderer_backend_context.h"

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/internal/renderer_backend_context_internal.h"
#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/core/renderer_backend_err_utils.h"

#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_backend.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_shader.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_vao.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_gpu_buffer.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_texture.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_frame_operations.h"

#include "config/build_config.h"

static void backend_api_initialize(void);
static const renderer_shader_vtable_t* shader_vtable_get(void);
static const renderer_vao_vtable_t* vao_vtable_get(void);
static const renderer_gpu_buffer_vtable_t* gpu_buffer_vtable_get(void);
static const renderer_texture_vtable_t* texture_vtable_get(void);
static const renderer_frame_operations_vtable_t* frame_operations_vtable_get(void);

renderer_backend_result_t renderer_backend_create(subsystem_allocator_t* allocator_, renderer_backend_context_t** out_backend_context_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;

    renderer_backend_context_t* tmp_backend_context = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_backend_context_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_backend_context_, ret, RENDERER_BACKEND_BAD_OPERATION);

    // Simulation.
    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(renderer_backend_context_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_backend_context);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_backend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("renderer_backend_create(%s) - subsystem_allocator_allocate failed.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    // shaderバックエンドメモリ確保+初期化
    tmp_backend_context->shader_vtable = shader_vtable_get();
    if(NULL == tmp_backend_context->shader_vtable) {
        // ここは引数チェックが事前にされているので通らないため、カバレッジは100にならないが、許容
        ret = RENDERER_BACKEND_RUNTIME_ERROR;
        ERROR_MESSAGE("renderer_backend_create(%s) - Failed to get shader vtable.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    // vaoバックエンドメモリ確保+初期化
    tmp_backend_context->vao_vtable = vao_vtable_get();
    if(NULL == tmp_backend_context->vao_vtable) {
        // ここは引数チェックが事前にされているので通らないため、カバレッジは100にならないが、許容
        ret = RENDERER_BACKEND_RUNTIME_ERROR;
        ERROR_MESSAGE("renderer_backend_create(%s) - Failed to get vao vtable.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    // GPU Buffer vtableの設定
    tmp_backend_context->gpu_buffer_vtable = gpu_buffer_vtable_get();
    if(NULL == tmp_backend_context->gpu_buffer_vtable) {
        // ここは引数チェックが事前にされているので通らないため、カバレッジは100にならないが、許容
        ret = RENDERER_BACKEND_RUNTIME_ERROR;
        ERROR_MESSAGE("renderer_backend_create(%s) - Failed to get gpu_buffer vtable.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    // Textureバックエンドメモリ確保+初期化
    tmp_backend_context->texture_vtable = texture_vtable_get();
    if(NULL == tmp_backend_context->texture_vtable) {
        // ここは引数チェックが事前にされているので通らないため、カバレッジは100にならないが、許容
        ret = RENDERER_BACKEND_RUNTIME_ERROR;
        ERROR_MESSAGE("renderer_backend_create(%s) - Failed to get texture vtable.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    // Frame Operations.
    tmp_backend_context->frame_operations_vtable = frame_operations_vtable_get();
    if(NULL == tmp_backend_context->frame_operations_vtable) {
        ret = RENDERER_BACKEND_RUNTIME_ERROR;
        ERROR_MESSAGE("renderer_backend_create(%s) - Failed to get frame_operations vtable.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    // Backend API初期化
    backend_api_initialize();

    // commit.
    *out_backend_context_ = tmp_backend_context;

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    // リニアアロケータで確保したメモリは個別解放不可であるためクリーンナップ処理はなし
    return ret;
}

void renderer_backend_deinitialize(renderer_backend_context_t* backend_context_) {
    if(NULL == backend_context_) {
        goto cleanup;
    }
    // 現状では特に必要な処理はなし(リニアロケータによるメモリ確保のため、backend_context_のリソース解放は不要)
cleanup:
    return;
}

bool renderer_backend_is_valid(const renderer_backend_context_t* backend_context_) {
    if(NULL == backend_context_) {
        return false;
    }

    if(NULL == shader_vtable_get() || backend_context_->shader_vtable != shader_vtable_get()) {
        return false;
    }
    if(NULL == vao_vtable_get() || backend_context_->vao_vtable != vao_vtable_get()) {
        return false;
    }
    if(NULL == gpu_buffer_vtable_get() || backend_context_->gpu_buffer_vtable != gpu_buffer_vtable_get()) {
        return false;
    }
    if(NULL == texture_vtable_get() || backend_context_->texture_vtable != texture_vtable_get()) {
        return false;
    }
    if(NULL == frame_operations_vtable_get() || backend_context_->frame_operations_vtable != frame_operations_vtable_get()) {
        return false;
    }

    return true;
}

static void backend_api_initialize(void) {
#if defined(GLCE_BUILD_GRAPHICS_API_GL33)
    gl33_backend_initialize();
#endif
}

static const renderer_shader_vtable_t* shader_vtable_get(void) {
#if defined(GLCE_BUILD_GRAPHICS_API_GL33)
    return gl33_shader_vtable_get();
#else
    return NULL;
#endif
}

static const renderer_vao_vtable_t* vao_vtable_get(void) {
#if defined(GLCE_BUILD_GRAPHICS_API_GL33)
    return gl33_vao_vtable_get();
#else
    return NULL;
#endif
}

static const renderer_gpu_buffer_vtable_t* gpu_buffer_vtable_get(void) {
#if defined(GLCE_BUILD_GRAPHICS_API_GL33)
    return gl33_gpu_buffer_vtable_get();
#else
    return NULL;
#endif
}

static const renderer_texture_vtable_t* texture_vtable_get(void) {
#if defined(GLCE_BUILD_GRAPHICS_API_GL33)
    return gl33_texture_vtable_get();
#else
    return NULL;
#endif
}

static const renderer_frame_operations_vtable_t* frame_operations_vtable_get(void) {
#if defined(GLCE_BUILD_GRAPHICS_API_GL33)
    return gl33_frame_operations_vtable_get();
#else
    return NULL;
#endif
}
