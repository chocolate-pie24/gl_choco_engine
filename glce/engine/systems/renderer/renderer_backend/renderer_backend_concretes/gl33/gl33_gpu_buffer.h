// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @ingroup renderer
 *
 * @file gl33_gpu_buffer.h
 * @author chocolate-pie24
 * @brief renderer backendがGPU Buffer機能をOpenGL3.3で実現できるように、renderer_gpu_buffer_vtable_tのOpenGL3.3具体実装を提供する
 *
 * @date 2026-01-03
 *
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_RENDERER_BACKEND_CONCRETES_GL33_GL33_GPU_BUFFER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_RENDERER_BACKEND_CONCRETES_GL33_GL33_GPU_BUFFER_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct renderer_gpu_buffer_vtable renderer_gpu_buffer_vtable_t;

/**
 * @brief OpenGL3.3用GPU Buffer仮想関数テーブル(vtable)を取得する
 *
 * @return const renderer_gpu_buffer_vtable_t* OpenGL3.3用GPU Buffer vtable
 */
const renderer_gpu_buffer_vtable_t* gl33_gpu_buffer_vtable_get(void);

#ifdef __cplusplus
}
#endif
#endif
