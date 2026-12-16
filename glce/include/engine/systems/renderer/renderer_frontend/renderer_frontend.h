// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_RENDERER_FRONTEND_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_RENDERER_FRONTEND_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "engine/base/linmath.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

typedef struct renderer_frontend renderer_frontend_t;

typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct directional_light directional_light_t;
typedef struct ambient_light ambient_light_t;

typedef struct ui_mesh_config ui_mesh_config_t;
typedef struct untextured_mesh_config untextured_mesh_config_t;

typedef struct line_vertex line_vertex_t;
typedef struct point_vertex point_vertex_t;
typedef struct ui_vertex ui_vertex_t;
typedef struct point_normal_vertex point_normal_vertex_t;

typedef struct line_mesh line_mesh_t;
typedef struct static_point_mesh static_point_mesh_t;
typedef struct dynamic_point_mesh dynamic_point_mesh_t;
typedef struct ui_mesh ui_mesh_t;
typedef struct untextured_mesh untextured_mesh_t;
typedef struct dynamic_ui_text_mesh dynamic_ui_text_mesh_t;
typedef struct static_ui_text_mesh static_ui_text_mesh_t;

typedef struct phong_material phong_material_t;

typedef struct aabb_3d aabb_3d_t;
typedef struct render_packet render_packet_t;

typedef struct line_geometry_import_config line_geometry_import_config_t;
typedef struct point_normal_geometry_import_config point_normal_geometry_import_config_t;
typedef struct phong_material_import_config phong_material_import_config_t;

typedef struct {
    size_t max_line_geometry_count;        // Line Geometry Registryに登録可能な最大line_geometryの数
    size_t max_point_mesh_geometry_count;       // Point Mesh Geometry Registryに登録可能な最大point_mesh_geometryの数
    size_t max_ui_mesh_geometry_count;          // UI Mesh Geometry Registryに登録可能な最大ui_mesh_geometryの数
    size_t max_texture_count;                   // Texture Registryに登録可能な最大texture数
    size_t max_point_normal_geometry_count;  // Point Normal Geometry Registryに登録可能な最大point_normal_geometryの数
    size_t max_phong_material_count;            // Phong Material Registryに登録可能な最大phong_materialの数
    size_t max_font_count;                      // Font Registryに登録可能なfont_atlas_asset_tの数
} renderer_registry_config_t;

/**
 * @brief Renderer FrontendのGPU Buffer容量設定
 *
 * @details
 * GPU Bufferの容量をGeometryのSemanticに基づく論理Capacityで指定する。
 * GPU BufferのByte Size、Buffer UsageおよびVertex Format等は
 * Renderer Frontend内部で決定する。
 *
 * max_allocation_countは、対応するGPU Buffer上で同時に
 * 生存可能なAllocation数の上限を指定する。
 */
typedef struct {
    // Line Mesh
    size_t line_capacity;                       /**< 同時に保持可能な総線分数（1線分につき2頂点） */
    size_t line_max_allocation_count;           /**< Line Geometry VBOの最大同時Allocation数 */

    // Point Mesh
    size_t static_point_capacity;               /**< Static VBOに同時に保持可能な総点数（1点につき1頂点） */
    size_t static_point_max_allocation_count;   /**< Static Point Mesh VBOの最大同時Allocation数 */
    size_t dynamic_point_capacity;              /**< Dynamic VBOに1フレーム内で保持可能な総点数 */

    // UI Mesh
    size_t ui_capacity;                         /**< 同時に保持可能な総UI Geometry数（1 Geometryにつき4頂点、6 Index） */
    size_t ui_max_allocation_count;             /**< UI Mesh VBOおよびEBOそれぞれの最大同時Allocation数 */

    // Untextured Mesh
    size_t point_normal_triangle_capacity;       /**< VBOに同時に保持可能な総三角形数 */
    size_t point_normal_max_allocation_count;      /**< Untextured Mesh VBOの最大同時Allocation数 */

    // UI Text Mesh
    size_t static_glyph_capacity;               /**< Static VBOに同時に保持可能な総Glyph数（上限16384） */
    size_t static_glyph_max_allocation_count;    /**< Static UI Text Mesh VBOの最大同時Allocation数 */
    size_t dynamic_glyph_capacity;              /**< Dynamic VBOに1フレーム内で保持可能な総Glyph数（上限16384） */
} renderer_gpu_buffer_config_t;

// TODO: Render Resourceごとにモジュール分割(renderer_frontend_tの内部構造をinternal headerに含める)
typedef struct {
    renderer_registry_config_t registry_config;
    renderer_gpu_buffer_config_t gpu_buffer_config;
} renderer_frontend_config_t;

renderer_frontend_result_t renderer_frontend_create(const renderer_frontend_config_t* config_, subsystem_allocator_t* allocator_, const char* executable_directory_, const char* shader_dir_, renderer_frontend_t** out_renderer_frontend_);

void renderer_frontend_deinitialize(renderer_frontend_t* renderer_frontend_);

renderer_frontend_result_t renderer_frontend_draw_packet(render_packet_t* render_packet_, renderer_frontend_t* renderer_frontend_);

//////////////////////////////////////////////////////////////////////////////////////////
// Frame Operations.
//////////////////////////////////////////////////////////////////////////////////////////
void renderer_frontend_depth_test_set(renderer_frontend_t* renderer_frontend_, bool enable_);

void renderer_frontend_blend_set(renderer_frontend_t* renderer_frontend_, bool enable_);

renderer_frontend_result_t renderer_frontend_viewport_set(renderer_frontend_t* renderer_frontend_, int32_t x_, int32_t y_, int32_t framebuffer_width_, int32_t framebuffer_height_);

void renderer_frontend_framebuffer_clear(renderer_frontend_t* renderer_frontend_, uint32_t mask_);

renderer_frontend_result_t renderer_frontend_draw_arrays(renderer_frontend_t* renderer_frontend_, rendering_primitive_t primitive_, const draw_range_t* draw_range_);

//////////////////////////////////////////////////////////////////////////////////////////
// for Untexture Mesh
//////////////////////////////////////////////////////////////////////////////////////////
/**
 * @brief 登録済みのUntextured Meshを描画する
 *
 * @details
 * Geometry IDからDraw Range、Material IDからMaterialを取得する。
 * ShaderにMaterialとModel Matrixを設定し、指定Geometryを描画する。
 *
 * model_matrix_は呼び出し中のみborrowする。
 * GeometryとMaterialの登録状態および所有権は変更しない。
 *
 * @param[in,out] renderer_frontend_ 描画に使用するFrontend
 * @param[in] geometry_id_ 登録済みGeometry ID
 * @param[in] material_id_ 登録済みMaterial ID
 * @param[in] model_matrix_ 描画対象のModel Matrix
 *
 * @retval RENDERER_FRONTEND_SUCCESS 描画成功
 * @retval RENDERER_FRONTEND_INVALID_ARGUMENT 引数または指定IDが不正
 * @retval RENDERER_FRONTEND_LIMIT_EXCEEDED Draw Rangeが描画APIの値域を超過
 * @retval RENDERER_FRONTEND_OVERFLOW Draw Rangeの算術計算でoverflowを検出
 * @return その他、Shader操作の失敗を変換したResult
 */
// TODO: private helper化
renderer_frontend_result_t renderer_frontend_untextured_mesh_draw(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

/**
 * @brief Untextured Mesh描画用のView / Projection MatrixおよびLightを更新する
 *
 * @details
 * 指定された行列とLightの情報をShaderへ設定する。
 * Directional Lightの方向はView座標系へ変換して設定する。
 *
 * 入力された行列とLightは呼び出し中のみborrowし、所有権を取得しない。
 * 更新途中で失敗した場合、先行するShader Stateの変更は残り得る。
 *
 * @param[in,out] renderer_frontend_ 更新対象のFrontend
 * @param[in] view_matrix_ View Matrix
 * @param[in] projection_matrix_ Projection Matrix
 * @param[in] directional_light_ Directional Light
 * @param[in] ambient_light_ Ambient Light
 *
 * @retval RENDERER_FRONTEND_SUCCESS 更新成功
 * @retval RENDERER_FRONTEND_INVALID_ARGUMENT 引数不正
 * @return その他、Shader操作の失敗を変換したResult
 */
renderer_frontend_result_t renderer_frontend_untextured_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_, const directional_light_t* directional_light_, const ambient_light_t* ambient_light_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_import(renderer_frontend_t* renderer_frontend_, const point_normal_geometry_import_config_t* geometry_config_, const phong_material_import_config_t* material_config_, untextured_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* geometry_resource_name_, const char* material_resource_name_, untextured_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_point_normal_geometry_resource_exists(renderer_frontend_t* renderer_frontend_, const char* resource_name_, bool* out_exists_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_release(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_);

renderer_frontend_result_t renderer_frontend_point_normal_geometry_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_, aabb_3d_t* out_aabb_);

//////////////////////////////////////////////////////////////////////////////////////////
// for Line Mesh
//////////////////////////////////////////////////////////////////////////////////////////
// TODO: private helper化
renderer_frontend_result_t renderer_frontend_line_mesh_draw(renderer_frontend_t* renderer_frontend_, const line_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

renderer_frontend_result_t renderer_frontend_line_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_);

renderer_frontend_result_t renderer_frontend_line_mesh_import(renderer_frontend_t* renderer_frontend_, const line_geometry_import_config_t* geometry_config_, line_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_line_mesh_create(renderer_frontend_t* renderer_frontend_, const char* resource_name_, const line_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, line_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_line_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* resource_name_, line_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_line_geometry_resource_exists(renderer_frontend_t* renderer_frontend_, const char* resource_name_, bool* out_exists_);

renderer_frontend_result_t renderer_frontend_line_mesh_release(renderer_frontend_t* renderer_frontend_, const line_mesh_t* mesh_);

//////////////////////////////////////////////////////////////////////////////////////////
// for Point Mesh
//////////////////////////////////////////////////////////////////////////////////////////
// TODO: private helper化
renderer_frontend_result_t renderer_frontend_static_point_mesh_draw(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_draw(renderer_frontend_t* renderer_frontend_, const dynamic_point_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

renderer_frontend_result_t renderer_frontend_point_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_);

renderer_frontend_result_t renderer_frontend_static_point_mesh_import_from_vertices(renderer_frontend_t* renderer_frontend_, const char* resource_name_, const point_vertex_t* vertices_, size_t vertex_count_, static_point_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_import_from_vertices(renderer_frontend_t* renderer_frontend_, const point_vertex_t* vertices_, size_t vertex_count_, dynamic_point_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_static_point_mesh_release(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_);

renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_vbo_reset(renderer_frontend_t* renderer_frontend_);

//////////////////////////////////////////////////////////////////////////////////////////
// for UI Mesh
//////////////////////////////////////////////////////////////////////////////////////////
// TODO: private helper化
renderer_frontend_result_t renderer_frontend_ui_mesh_draw(renderer_frontend_t* renderer_frontend_, const ui_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

renderer_frontend_result_t renderer_frontend_ui_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_);

renderer_frontend_result_t renderer_frontend_ui_mesh_import_from_file(renderer_frontend_t* renderer_frontend_, const ui_mesh_config_t* config_, const char* asset_root_path_, ui_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_ui_mesh_import_from_solid_color(renderer_frontend_t* renderer_frontend_, const ui_mesh_config_t* config_, const char* asset_root_path_, uint8_t red_, uint8_t green_, uint8_t blue_, ui_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_ui_mesh_release(renderer_frontend_t* renderer_frontend_, const ui_mesh_t* mesh_);

//////////////////////////////////////////////////////////////////////////////////////////
// for UI Text Mesh
//////////////////////////////////////////////////////////////////////////////////////////
renderer_frontend_result_t renderer_frontend_dynamic_ui_text_mesh_draw(renderer_frontend_t* renderer_frontend_, const dynamic_ui_text_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

renderer_frontend_result_t renderer_frontend_static_ui_text_mesh_draw(renderer_frontend_t* renderer_frontend_, const static_ui_text_mesh_t* mesh_, const mat4x4f_t* model_matrix_);

renderer_frontend_result_t renderer_frontend_ui_text_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_);

renderer_frontend_result_t renderer_frontend_dynamic_ui_text_mesh_vbo_reset(renderer_frontend_t* renderer_frontend_);

renderer_frontend_result_t renderer_frontend_font_import(renderer_frontend_t* renderer_frontend_, const char* font_name_, int32_t cell_width_, int32_t cell_height_, uint16_t* out_font_id_);

renderer_frontend_result_t renderer_frontend_font_release(renderer_frontend_t* renderer_frontend_, uint16_t font_id_);

renderer_frontend_result_t renderer_frontend_dynamic_ui_text_mesh_import(renderer_frontend_t* renderer_frontend_, uint16_t font_id_, size_t text_count_, const char* const* texts_, const vec2f_t* positions_, vec4u8_t color_, dynamic_ui_text_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_static_ui_text_mesh_import(renderer_frontend_t* renderer_frontend_, uint16_t font_id_, size_t text_count_, const char* const* texts_, const vec2f_t* positions_, vec4u8_t color_, static_ui_text_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_static_ui_text_mesh_release(renderer_frontend_t* renderer_frontend_, const static_ui_text_mesh_t* mesh_);

//////////////////////////////////////////////////////////////////////////////////////////
// Validator
//////////////////////////////////////////////////////////////////////////////////////////
bool renderer_frontend_is_valid(const renderer_frontend_t* renderer_frontend_);

// 正常なRenderer Frontendに対して実行するAPI
void renderer_frontend_gpu_buffer_status_print(renderer_frontend_t* renderer_frontend_);

#ifdef __cplusplus
}
#endif
#endif
