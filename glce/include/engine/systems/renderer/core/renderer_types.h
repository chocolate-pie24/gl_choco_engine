// SPDX-License-Identifier: MIT
// Copyright (c) 2025 chocolate-pie24

/** @ingroup renderer
 *
 * @file renderer_types.h
 * @author chocolate-pie24
 * @brief レンダラーレイヤー全体で使用されるデータ型を提供する
 *
 * @date 2025-12-19
 *
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_CORE_RENDERER_TYPES_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_CORE_RENDERER_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief 上位層で頂点情報データ種別の識別にグラフィックスAPI固有の型を使用しないで済むよう、頂点情報のデータ種別を定義
 *
 */
typedef enum {
    BUFFER_USAGE_STATIC,    /**< データ種別: 頻繁に書き換わることのないデータ */
    BUFFER_USAGE_DYNAMIC,   /**< データ種別: 頻繁に書き換わるデータ */
} buffer_usage_t;

typedef struct draw_range {
    size_t first;   /**< 開始位置より前に存在する頂点(or Index)要素数 */
    size_t count;   /**< 描画を行う頂点(or Index)要素数 */
} draw_range_t;

typedef enum {
    RENDERING_PRIMITIVE_LINES,
    RENDERING_PRIMITIVE_TRIANGLES,
    RENDERING_PRIMITIVE_POINTS,
} rendering_primitive_t;

typedef enum {
  RENDERER_CLEAR_COLOR_BIT   = 1 << 0, // 0x01
  RENDERER_CLEAR_DEPTH_BIT   = 1 << 1, // 0x02
  RENDERER_CLEAR_STENCIL_BIT = 1 << 2, // 0x04
} renderer_clear_mask_t;

typedef enum {
    GPU_BUFFER_TARGET_VERTEX,
    GPU_BUFFER_TARGET_INDEX,
    GPU_BUFFER_TARGET_TRANSFER,
} gpu_buffer_target_t;

typedef enum {
    INDEX_TYPE_U16,
    INDEX_TYPE_U32,
} index_type_t;

/**
 * @brief Textureの描画用途に対応するTexture Unit Index。
 *
 * @note Texture Unit IndexはTexture Resource固有の属性ではなく、
 *       描画時のBinding用途によって決定される。
 */
typedef enum {
    TEXTURE_UNIT_DIFFUSE = 0,   /**< Diffuse Texture用。UIおよびFont Textureにも使用する。 */
    TEXTURE_UNIT_NORMAL = 1,    /**< Normal Texture用 */
    TEXTURE_UNIT_SPECULAR = 2,  /**< Specular Texture用 */
} texture_unit_index_t;

typedef enum {
    BUILTIN_TEXTURE_ID_RED = 0,
    BUILTIN_TEXTURE_ID_GREEN,
    BUILTIN_TEXTURE_ID_BLUE,
    BUILTIN_TEXTURE_ID_WHITE,
    BUILTIN_TEXTURE_ID_FLAT_NORMAL,
    MAX_BUILTIN_TEXTURE_COUNT,
} builtin_texture_ids;

bool buffer_usage_is_valid(buffer_usage_t usage_);

bool draw_range_is_valid(const draw_range_t* draw_range_);

bool rendering_primitive_is_valid(rendering_primitive_t primitive_);

bool gpu_buffer_target_is_valid(gpu_buffer_target_t target_);

bool index_type_is_valid(index_type_t index_type_);

/**
 * @brief Texture Unit IndexがRendererで定義された値であるか検証する。
 *
 * @param[in] unit_index_ 検証対象のTexture Unit Index
 *
 * @retval true 定義済みのTexture Unit Index
 * @retval false 未定義のTexture Unit Index
 */
bool texture_unit_index_is_valid(texture_unit_index_t unit_index_);

#ifdef __cplusplus
}
#endif
#endif
