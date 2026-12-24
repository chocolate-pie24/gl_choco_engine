// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_INTERNAL_RENDERER_FRONTEND_INTERNAL_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_INTERNAL_RENDERER_FRONTEND_INTERNAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

#include "engine/systems/renderer/core/renderer_types.h"

// Resource Registries.
typedef struct texture_registry texture_registry_t;
typedef struct font_registry font_registry_t;
typedef struct phong_material_registry phong_material_registry_t;

// GPU Buffer Managers.
typedef struct gpu_buffer_manager gpu_buffer_manager_t;
typedef struct linear_gpu_buffer_manager linear_gpu_buffer_manager_t;

// Shaders.
typedef struct line_mesh_shader line_mesh_shader_t;
typedef struct point_mesh_shader point_mesh_shader_t;
typedef struct ui_mesh_shader ui_mesh_shader_t;
typedef struct ui_text_mesh_shader ui_text_mesh_shader_t;
typedef struct untextured_mesh_shader untextured_mesh_shader_t;
typedef struct textured_mesh_shader textured_mesh_shader_t;

// Resource Managers.
typedef struct line_geometry_resource_manager line_geometry_resource_manager_t;
typedef struct static_point_geometry_resource_manager static_point_geometry_resource_manager_t;
typedef struct point_normal_geometry_resource_manager point_normal_geometry_resource_manager_t;
typedef struct ui_geometry_resource_manager ui_geometry_resource_manager_t;
typedef struct textured_geometry_resource_manager textured_geometry_resource_manager_t;

// Others.
typedef struct renderer_backend_vao renderer_backend_vao_t;
typedef struct renderer_backend_context renderer_backend_context_t;

typedef struct {
    // Other Registries
    font_registry_t* font_registry;
} resource_registries_t;

typedef struct {
    // UI Text Mesh
    gpu_buffer_manager_t* ui_text_mesh_static_vbo_manager;
    linear_gpu_buffer_manager_t* ui_text_mesh_dynamic_vbo_manager;
    linear_gpu_buffer_manager_t* ui_text_mesh_ebo_manager;  // EBOは生成時に書き込んだ全Index情報を使用し続けるためresetしてはいけない(Dynamic, Static共用)
} gpu_buffer_managers_t;

typedef struct {
    line_mesh_shader_t* shader;
    renderer_backend_vao_t* vao;
} line_mesh_render_resource_t;

// Static / Dynamic Pointはshaderを共有するため、render_resourceは共用とする
typedef struct {
    point_mesh_shader_t* shader;
    renderer_backend_vao_t* static_vao;
    renderer_backend_vao_t* dynamic_vao;
} point_mesh_render_resource_t;

typedef struct {
    ui_mesh_shader_t* shader;
    renderer_backend_vao_t* vao;
} ui_mesh_render_resource_t;

typedef struct {
    untextured_mesh_shader_t* shader;
    renderer_backend_vao_t* vao;
} untextured_mesh_render_resource_t;

typedef struct {
    ui_text_mesh_shader_t* shader;
    renderer_backend_vao_t* static_vao;
    renderer_backend_vao_t* dynamic_vao;
} ui_text_mesh_render_resource_t;

typedef struct {
    textured_mesh_shader_t* shader;
    renderer_backend_vao_t* vao;
} textured_mesh_render_resource_t;

/**
 * @brief Range Allocator方式のGPU Bufferの使用状況
 *
 * GPU Buffer Managerから取得したStatusと、描画要素単位に
 * 換算したGPU Bufferの容量および使用量を保持する。
 *
 * 描画要素の単位はrenderer_gpu_buffer_config_tの
 * 各Capacityの定義に従う。
 *
 * - Line Mesh: 線分（2頂点）
 * - Static Point Mesh: 点（1頂点）
 * - UI Mesh VBO: UI Geometry（4頂点）
 * - UI Mesh EBO: UI Geometry（6 Index）
 * - Untextured Mesh: 頂点（point_normal_vertex_t）
 * - Static UI Text Mesh: Glyph（4頂点）
 *
 * 本構造体はRenderer Frontend内部で永続保持する観測用Snapshotであり、
 * GPU Buffer Statusの表示APIが実行された際に更新される。
 *
 * GPU Bufferの管理状態そのものを構成するデータではないため、
 * Renderer FrontendのCanonical Validationの対象外とする。
 *
 * @note
 * used_element_countはAllocation済み領域のサイズを描画要素単位に
 * 換算した値であり、実際に格納されている描画要素数を
 * 保証するものではない。
 * Alignment Paddingも使用量に含まれ、換算時の端数は切り捨てる。
 *
 * @note
 * max_allocatable_sizeは連続空き領域のサイズとAlignmentに基づく値であり、
 * 最大同時Allocation数による制約は考慮しない。
 *
 * @see renderer_gpu_buffer_config_t
 *
 * @par AI支援
 * このドキュメントはChatGPT（OpenAI）を用いて草案を生成し、
 * プロジェクト作成者が内容を確認・修正した。
 */
typedef struct gpu_buffer_status {
    size_t gpu_buffer_size;         /**< GPU Bufferの総容量（Byte） */
    size_t allocated_size;          /**< Alignment Paddingを含むAllocation済み領域の合計サイズ（Byte） */
    size_t free_size;               /**< 全空き領域の合計サイズ（Byte） */
    size_t base_align;              /**< Allocation時のAlignment（Byte） */
    buffer_usage_t buffer_usage;    /**< GPU BufferのUsage */
    size_t allocation_count;        /**< 現在生存しているAllocation数 */
    size_t max_allocation_count;    /**< 最大同時Allocation数 */
    size_t free_block_count;        /**< 連続空き領域の数 */
    size_t largest_free_block_size; /**< 最大の連続空き領域のサイズ（Byte） */
    size_t max_allocatable_size;    /**< 最大連続空き領域をbase_alignの倍数に切り下げたサイズ（Byte） */
    size_t element_capacity;        /**< GPU Bufferの総容量を描画要素数に換算した値 */
    size_t used_element_count;      /**< Allocation済み領域のサイズを描画要素数に換算した値 */
} gpu_buffer_status_t;

/**
 * @brief Linear Range Allocator方式のGPU Bufferの使用状況
 *
 * Linear GPU Buffer Managerから取得したStatusと、描画要素単位に
 * 換算したGPU Bufferの容量および使用量を保持する。
 *
 * 描画要素の単位はrenderer_gpu_buffer_config_tの
 * 各Capacityの定義に従う。
 *
 * - Dynamic Point Mesh: 点（1頂点）
 * - Dynamic UI Text Mesh: Glyph（4頂点）
 * - Shared UI Text Mesh EBO: Glyph（6 Index）
 *
 * Shared UI Text Mesh EBOの容量はStatic Glyph Capacityと
 * Dynamic Glyph Capacityの大きい方に対応する。
 *
 * 本構造体はRenderer Frontend内部で永続保持する観測用Snapshotであり、
 * GPU Buffer Statusの表示APIが実行された際に更新される。
 *
 * GPU Bufferの管理状態そのものを構成するデータではないため、
 * Renderer FrontendのCanonical Validationの対象外とする。
 *
 * @note
 * used_sizeはLinear Range Allocatorの先頭から現在のAllocation位置までの
 * サイズであり、Alignment Paddingを含む。
 *
 * @note
 * used_element_countは使用済み領域のサイズを描画要素単位に
 * 換算した値であり、実際に格納されている描画要素数を
 * 保証するものではない。
 * Alignment Paddingも使用量に含まれ、換算時の端数は切り捨てる。
 *
 * @see renderer_gpu_buffer_config_t
 *
 * @par AI支援
 * このドキュメントはChatGPT（OpenAI）を用いて草案を生成し、
 * プロジェクト作成者が内容を確認・修正した。
 */
typedef struct linear_gpu_buffer_status {
    size_t gpu_buffer_size;         /**< GPU Bufferの総容量（Byte） */
    size_t used_size;               /**< Alignment Paddingを含む使用済み領域のサイズ（Byte） */
    size_t free_size;               /**< 未使用領域のサイズ（Byte） */
    size_t base_align;              /**< Allocation時のAlignment（Byte） */
    buffer_usage_t buffer_usage;    /**< GPU BufferのUsage */
    size_t element_capacity;        /**< GPU Bufferの総容量を描画要素数に換算した値 */
    size_t used_element_count;      /**< 使用済み領域のサイズを描画要素数に換算した値 */
} linear_gpu_buffer_status_t;

typedef struct gpu_buffer_statuses {
    gpu_buffer_status_t line_geometry_vbo;
    gpu_buffer_status_t static_point_mesh_vbo;
    // linear_gpu_buffer_status_t point_mesh_dynamic_vbo;
    gpu_buffer_status_t ui_mesh_vbo;
    gpu_buffer_status_t ui_mesh_ebo;
    gpu_buffer_status_t untextured_mesh_vbo;
    gpu_buffer_status_t ui_text_mesh_static_vbo;
    linear_gpu_buffer_status_t ui_text_mesh_dynamic_vbo;
    linear_gpu_buffer_status_t ui_text_mesh_ebo;
} gpu_buffer_statuses_t;

struct renderer_frontend {
    renderer_backend_context_t* renderer_backend_context;

    // Resource Managers.
    line_geometry_resource_manager_t* line_geometry_resource_manager;
    point_normal_geometry_resource_manager_t* point_normal_geometry_resource_manager;
    static_point_geometry_resource_manager_t* static_point_geometry_resource_manager;
    ui_geometry_resource_manager_t* ui_geometry_resource_manager;
    textured_geometry_resource_manager_t* textured_geometry_resource_manager;

    // Resource Registries.
    texture_registry_t* texture_registry;
    phong_material_registry_t* phong_material_registry;

    // GPU Buffer Managers.(Resource Managerを設けないgeometry用)
    linear_gpu_buffer_manager_t* dynamic_point_vbo_manager;

    line_mesh_render_resource_t* line_mesh_render_resource;
    point_mesh_render_resource_t* point_mesh_render_resource;
    ui_mesh_render_resource_t* ui_mesh_render_resource;
    untextured_mesh_render_resource_t* untextured_mesh_render_resource;
    ui_text_mesh_render_resource_t* ui_text_mesh_render_resource;
    textured_mesh_render_resource_t* textured_mesh_render_resource;

    resource_registries_t* resource_registries;
    gpu_buffer_managers_t* gpu_buffer_managers;

    gpu_buffer_statuses_t gpu_buffer_statuses;
};

#ifdef __cplusplus
}
#endif
#endif
