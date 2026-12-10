// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_BUFFER_MANAGERS_LINEAR_GPU_BUFFER_MANAGER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_BUFFER_MANAGERS_LINEAR_GPU_BUFFER_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"

typedef struct linear_gpu_buffer_manager_config {
    size_t gpu_buffer_size;         /**< GPU Bufferおよび論理memory poolの総サイズ(byte) */
    size_t base_align;              /**< 全allocationへ適用する固定base alignment(byte) */
    buffer_usage_t buffer_usage;    /**< Renderer Backendへ指定するbuffer usage */
} linear_gpu_buffer_manager_config_t;

typedef struct linear_gpu_buffer_manager_status {
    size_t gpu_buffer_size;
    size_t used_size;
    size_t free_size;
    size_t base_align;
    buffer_usage_t buffer_usage;
} linear_gpu_buffer_manager_status_t;

typedef struct linear_gpu_buffer_manager linear_gpu_buffer_manager_t;

typedef struct renderer_backend_context renderer_backend_context_t; /**< Renderer Backend Contextのopaque型 */

buffer_manager_result_t linear_gpu_buffer_manager_create(renderer_backend_context_t* backend_context_, const linear_gpu_buffer_manager_config_t* config_, linear_gpu_buffer_manager_t** out_buffer_manager_);

void linear_gpu_buffer_manager_destroy(linear_gpu_buffer_manager_t** buffer_manager_);

// NOTE: エラーチェックが不要の場合はout_allocated_はNULLで良い
buffer_manager_result_t linear_gpu_buffer_manager_write(linear_gpu_buffer_manager_t* buffer_manager_, size_t size_, const void* write_data_, size_t* out_offset_);

buffer_manager_result_t linear_gpu_buffer_manager_reset(linear_gpu_buffer_manager_t* buffer_manager_);

buffer_manager_result_t linear_gpu_buffer_manager_bind(linear_gpu_buffer_manager_t* buffer_manager_, gpu_buffer_target_t target_);

buffer_manager_result_t linear_gpu_buffer_manager_unbind(const linear_gpu_buffer_manager_t* buffer_manager_, gpu_buffer_target_t target_);

bool linear_gpu_buffer_manager_config_is_valid(const linear_gpu_buffer_manager_config_t* config_);

bool linear_gpu_buffer_manager_is_valid(const linear_gpu_buffer_manager_t* buffer_manager_);

bool linear_gpu_buffer_manager_is_in_range(const linear_gpu_buffer_manager_t* buffer_manager_, size_t offset_, size_t size_);

// 正常なbuffer_manager_に対して実行するAPI
void linear_gpu_buffer_manager_status_get(const linear_gpu_buffer_manager_t* buffer_manager_, linear_gpu_buffer_manager_status_t* out_status_);

#ifdef __cplusplus
}
#endif
#endif
