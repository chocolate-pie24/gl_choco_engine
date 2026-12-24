// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup core
 *
 * @file vertex.h
 * @author chocolate-pie24
 * @brief 形状データを構成する基本的な幾何情報構造体定義
 *
 * @date 2026-05-14
 *
 */
#ifndef GLCE_ENGINE_CORE_GEOMETRY_PRIMITIVE_VERTEX_H
#define GLCE_ENGINE_CORE_GEOMETRY_PRIMITIVE_VERTEX_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

#include "engine/base/linmath.h"

/**
 * @brief ui geometry用頂点情報構造体
 *
 */
typedef struct ui_vertex {
    vec2f_t position;   /**< 頂点座標 */
    vec2f_t tex_coord;  /**< テクスチャUV座標 */
} ui_vertex_t;

typedef struct ui_text_vertex {
    vec2f_t position;   /**< 頂点座標 */
    vec2u16_t tex_coord;  /**< テクスチャUV座標(font atlasのpixel座標) */
} ui_text_vertex_t;

/**
 * @brief 線分描画用頂点情報構造体
 *
 */
typedef struct line_vertex {
    vec3f_t position;   /**< 線分の頂点座標 */
    vec4u8_t color;     /**< 色情報 */
} line_vertex_t;

/**
 * @brief ポイント描画用頂点情報構造体
 *
 * @note 当初は、colorをMaterial情報として扱い、座標と色をそれぞれ別のVBOで管理する予定だった。
 * しかし、座標と色を別VBOに格納する場合でも、両者は同一の論理頂点インデックスに配置する必要がある。
 *
 * そのためcolorをMaterial Subsystemで管理すると、
 * Geometry Pipelineで確保した頂点範囲をMaterial Pipelineへ引き渡し、同じ頂点範囲へ色情報を書き込まなければならない。
 *
 * この依存関係はpoint meshに固有であり、ほかのmeshではGeometryとMaterialを独立して管理できる。
 * mesh種別間でGeometryとMaterialの責務境界を統一し、両Pipelineを不要に依存させないため、pointごとの色情報はpoint_vertex_tに含める。
 *
 */
typedef struct point_vertex {
    vec3f_t position;   /**< 頂点座標 */
    vec4u8_t color;     /**< 色情報 */
} point_vertex_t;

/**
 * @brief 頂点座標と法線を持つ頂点情報構造体
 *
 */
typedef struct point_normal_vertex {
    vec3f_t position;   /**< 頂点座標 */
    vec4i8_t normal;    /**< [Nx, Ny, Nz] + padding(4byte境界に揃えるため) */
} point_normal_vertex_t;

typedef struct textured_vertex {
    vec3f_t position;
    vec4i8_t normal;    // 第四成分はpadding
    vec2f_t tex_coord;
    vec4i8_t tangent;   // 第四成分はhandness(右手系(127) or 左手系(-127))
} textured_vertex_t;

bool line_vertices_transform(line_vertex_t* vertices_, size_t vertex_count_, const mat4x4f_t* transform_);

bool point_vertices_transform(point_vertex_t* vertices_, size_t vertex_count_, const mat4x4f_t* transform_);

bool ui_vertices_transform(ui_vertex_t* vertices_, size_t vertex_count_, const mat4x4f_t* transform_);

bool point_normal_vertices_transform(point_normal_vertex_t* vertices_, size_t vertex_count_, const mat4x4f_t* transform_);

bool ui_vertex_is_valid(const ui_vertex_t* vertex_);

bool line_vertex_is_valid(const line_vertex_t* vertex_);

bool point_vertex_is_valid(const point_vertex_t* vertex_);

bool point_normal_vertex_is_valid(const point_normal_vertex_t* vertex_);

bool textured_vertex_is_valid(const textured_vertex_t* vertex_);

#ifdef __cplusplus
}
#endif
#endif
