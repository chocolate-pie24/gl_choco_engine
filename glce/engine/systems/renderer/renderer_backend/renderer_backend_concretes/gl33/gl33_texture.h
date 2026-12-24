// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @ingroup renderer
 *
 * @file gl33_texture.h
 * @author chocolate-pie24
 * @brief OpenGL 3.3によるTexture操作のConcrete実装を提供する。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_RENDERER_BACKEND_CONCRETES_GL33_GL33_TEXTURE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_RENDERER_BACKEND_CONCRETES_GL33_GL33_TEXTURE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

typedef struct renderer_texture_vtable renderer_texture_vtable_t;

/**
 * @brief OpenGL 3.3用Texture操作vtableを取得する。
 *
 * @return 静的に保持されるTexture操作vtableへのBorrowed Pointer。
 */
const renderer_texture_vtable_t* gl33_texture_vtable_get(void);

#ifdef __cplusplus
}
#endif
#endif
