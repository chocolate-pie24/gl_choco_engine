// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_BUFFER_MANAGERS_GPU_BUFFER_MANAGER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_BUFFER_MANAGERS_GPU_BUFFER_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"

typedef struct range_allocation range_allocation_t;

typedef struct gpu_buffer_manager_config {
    size_t gpu_buffer_size;                /**< GPU Bufferおよび論理memory poolの総サイズ(byte) */
    size_t max_allocation_count;    /**< 同時に生存できるallocation数の上限 */
    size_t base_align;              /**< 全allocationへ適用する固定base alignment(byte) */
    buffer_usage_t buffer_usage;    /**< Renderer Backendへ指定するbuffer usage */
} gpu_buffer_manager_config_t;

typedef struct gpu_buffer_manager_status {
    size_t gpu_buffer_size;
    size_t allocated_size;
    size_t free_size;
    size_t base_align;
    buffer_usage_t buffer_usage;
    size_t allocation_count;
    size_t max_allocation_count;
    size_t free_block_count;
    size_t largest_free_block_size;
    size_t max_allocatable_size;
} gpu_buffer_manager_status_t;

typedef struct gpu_buffer_manager gpu_buffer_manager_t;

typedef struct renderer_backend_context renderer_backend_context_t; /**< Renderer Backend Contextのopaque型 */

buffer_manager_result_t gpu_buffer_manager_create(renderer_backend_context_t* backend_context_, const gpu_buffer_manager_config_t* config_, gpu_buffer_manager_t** out_buffer_manager_);

void gpu_buffer_manager_destroy(gpu_buffer_manager_t** buffer_manager_);

buffer_manager_result_t gpu_buffer_manager_write(gpu_buffer_manager_t* buffer_manager_, size_t size_, const void* write_data_, range_allocation_t* out_allocation_handle_);

buffer_manager_result_t gpu_buffer_manager_free(gpu_buffer_manager_t* buffer_manager_, const range_allocation_t* allocation_handle_);

buffer_manager_result_t gpu_buffer_manager_bind(gpu_buffer_manager_t* buffer_manager_, gpu_buffer_target_t target_);

buffer_manager_result_t gpu_buffer_manager_unbind(const gpu_buffer_manager_t* buffer_manager_, gpu_buffer_target_t target_);

bool gpu_buffer_manager_config_is_valid(const gpu_buffer_manager_config_t* config_);

bool gpu_buffer_manager_is_valid(const gpu_buffer_manager_t* buffer_manager_);

// 正常なbuffer_manager_に対して実行するAPI
void gpu_buffer_manager_status_get(const gpu_buffer_manager_t* buffer_manager_, gpu_buffer_manager_status_t* out_status_);

void gpu_buffer_manager_status_print(const gpu_buffer_manager_status_t* status_);

void gpu_buffer_manager_validation_report(const gpu_buffer_manager_t* buffer_manager_);

bool gpu_buffer_manager_is_in_range(const gpu_buffer_manager_t* buffer_manager_, size_t offset_, size_t size_);

#ifdef __cplusplus
}
#endif
#endif
