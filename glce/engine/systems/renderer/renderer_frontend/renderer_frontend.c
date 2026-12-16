// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_frontend/renderer_frontend.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "engine/base/progress_bar.h"
#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"
#include "engine/base/linmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"
#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"
#include "engine/core/geometry_primitive/aabb_3d.h"

#include "engine/containers/choco_string.h"

#include "engine/io_utils/fs_path.h"

#include "engine/light/directional_light.h"
#include "engine/light/ambient_light.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_context.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_frame_operations.h"
#include "engine/systems/renderer/renderer_backend/renderer_backend_vao.h"

#include "engine/systems/renderer/resources/loaders/phong_material_config_loader.h"
#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/stl_ascii_loader.h"

#include "engine/systems/renderer/resources/geometries/conversion/geometry_conversion.h"
#include "engine/systems/renderer/resources/geometries/ui_text_mesh_geometry.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"
#include "engine/systems/renderer/resources/buffer_managers/linear_gpu_buffer_manager.h"

#include "engine/systems/renderer/resources/shaders/core/shader_resource_types.h"
#include "engine/systems/renderer/resources/shaders/line_mesh_shader.h"
#include "engine/systems/renderer/resources/shaders/point_mesh_shader.h"
#include "engine/systems/renderer/resources/shaders/ui_mesh_shader.h"
#include "engine/systems/renderer/resources/shaders/untextured_mesh_shader.h"
#include "engine/systems/renderer/resources/shaders/ui_text_mesh_shader.h"

#include "engine/systems/renderer/resources/textures/texture_resource.h"

#include "engine/systems/renderer/resources/fonts/font_catalog.h"

#include "engine/systems/renderer/resources/meshes/line_mesh.h"
#include "engine/systems/renderer/resources/meshes/point_mesh.h"
#include "engine/systems/renderer/resources/meshes/ui_mesh.h"
#include "engine/systems/renderer/resources/meshes/untextured_mesh.h"
#include "engine/systems/renderer/resources/meshes/ui_text_mesh.h"

#include "engine/systems/renderer/resources/registries/geometries/point_mesh_geometry_registry.h"
#include "engine/systems/renderer/resources/registries/geometries/ui_mesh_geometry_registry.h"

#include "engine/systems/renderer/resources/registries/font/font_registry.h"
#include "engine/systems/renderer/resources/registries/texture/texture_registry.h"
#include "engine/systems/renderer/resources/registries/materials/phong_material_registry.h"

#include "engine/systems/renderer/resources/pipelines/import_configs/line_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/line_geometry_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/phong_material_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/phong_material_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/point_normal_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/point_normal_geometry_import_config_internal.h"

#include "engine/systems/renderer/resources/pipelines/geometries/line_geometry_resource_manager.h"
#include "engine/systems/renderer/resources/pipelines/geometries/point_mesh_geometry_pipeline.h"
#include "engine/systems/renderer/resources/pipelines/geometries/ui_mesh_geometry_pipeline.h"
#include "engine/systems/renderer/resources/pipelines/geometries/point_normal_geometry_resource_manager.h"

#include "engine/systems/renderer/resources/pipelines/texture/texture_pipeline.h"
#include "engine/systems/renderer/resources/pipelines/font/font_pipeline.h"

#include "engine/systems/renderer/render_packet/core/render_packet_types.h"
#include "engine/systems/renderer/render_packet/render_packet.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_err_utils.h"

/*
 * Module validation policy.
 * Renderer Frontendは、ResourceのSemantic Validationを各下位モジュールへ委譲する。
 * create()およびdeinitialize()では、Frontend全体のOwnership Closureを検証するため、DEBUG / TESTにおいてCanonical Validatorを実行する。
 * その他の公開APIでは、Frontend全体のCanonical Validatorを実行しない。
 * 各APIは自身のPrecondition、Orchestrationに固有の整合条件、RollbackおよびCommitの成立条件を検証する。
 * RELEASEでは、APIを安全かつ有界に実行するために必要な条件を検証し、内部Invariantの診断を目的とするCanonical Validationは実行しない。
 */

// 将来的にrenderer_frontend/render_resourcesに移しても良い(ただしapplicationには非公開とし、窓口はあくまでrenderer_frontendにする)

typedef struct {
    // Geometry Registries
    point_mesh_geometry_registry_t* point_mesh_geometry_registry;
    ui_mesh_geometry_registry_t* ui_mesh_geometry_registry;

    // Other Registries
    texture_registry_t* texture_registry;
    font_registry_t* font_registry;
} resource_registries_t;

typedef struct {
    // Point Mesh
    gpu_buffer_manager_t* point_mesh_static_vbo_manager;
    linear_gpu_buffer_manager_t* point_mesh_dynamic_vbo_manager;

    // UI Mesh
    gpu_buffer_manager_t* ui_mesh_vbo_manager;
    gpu_buffer_manager_t* ui_mesh_ebo_manager;

    // UI Text Mesh
    gpu_buffer_manager_t* ui_text_mesh_static_vbo_manager;
    linear_gpu_buffer_manager_t* ui_text_mesh_dynamic_vbo_manager;
    linear_gpu_buffer_manager_t* ui_text_mesh_ebo_manager;  // EBOは生成時に書き込んだ全Index情報を使用し続けるためresetしてはいけない(Dynamic, Static共用)
} gpu_buffer_managers_t;

typedef struct {
    line_mesh_shader_t* shader;
    renderer_backend_vao_t* vao;
} line_mesh_render_resource_t;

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
    gpu_buffer_status_t point_mesh_static_vbo;
    linear_gpu_buffer_status_t point_mesh_dynamic_vbo;
    gpu_buffer_status_t ui_mesh_vbo;
    gpu_buffer_status_t ui_mesh_ebo;
    gpu_buffer_status_t untextured_mesh_vbo;
    gpu_buffer_status_t ui_text_mesh_static_vbo;
    linear_gpu_buffer_status_t ui_text_mesh_dynamic_vbo;
    linear_gpu_buffer_status_t ui_text_mesh_ebo;
} gpu_buffer_statuses_t;

struct renderer_frontend {
    renderer_backend_context_t* renderer_backend_context;

    line_geometry_resource_manager_t* line_geometry_resource_manager;
    point_normal_geometry_resource_manager_t* point_normal_geometry_resource_manager;
    phong_material_registry_t* phong_material_registry;

    line_mesh_render_resource_t* line_mesh_render_resource;
    point_mesh_render_resource_t* point_mesh_render_resource;
    ui_mesh_render_resource_t* ui_mesh_render_resource;
    untextured_mesh_render_resource_t* untextured_mesh_render_resource;
    ui_text_mesh_render_resource_t* ui_text_mesh_render_resource;

    resource_registries_t* resource_registries;
    gpu_buffer_managers_t* gpu_buffer_managers;

    gpu_buffer_statuses_t gpu_buffer_statuses;
};

static renderer_frontend_result_t resource_managers_create(renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, const renderer_frontend_config_t* config_, line_geometry_resource_manager_t** out_line_geometry_resource_manager_, point_normal_geometry_resource_manager_t** out_point_normal_geometry_resource_manager_);
static renderer_frontend_result_t resource_managers_deinitialize(renderer_frontend_t* renderer_frontend_);

static renderer_frontend_result_t resource_registries_create(subsystem_allocator_t* allocator_, const renderer_registry_config_t* config_, resource_registries_t** out_registries_);
static void resource_registries_deinitialize(renderer_frontend_t* renderer_frontend_);

static renderer_frontend_result_t gpu_buffer_managers_create(subsystem_allocator_t* allocator_, const renderer_gpu_buffer_config_t *config_, renderer_backend_context_t* backend_context_, gpu_buffer_managers_t** out_buffer_managers_);
static void gpu_buffer_managers_deinitialize(gpu_buffer_managers_t* buffer_managers_);

static renderer_frontend_result_t line_mesh_render_resource_create(subsystem_allocator_t* allocator_, line_geometry_resource_manager_t* resource_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, line_mesh_render_resource_t** out_render_resource_);
static void line_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, line_mesh_render_resource_t* render_resource_);
static renderer_frontend_result_t line_mesh_shader_attribute_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, line_geometry_resource_manager_t* resource_manager_);
static renderer_frontend_result_t line_geometry_import_or_acquire(line_geometry_resource_manager_t* resource_manager_, const line_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_);

static renderer_frontend_result_t point_mesh_render_resource_create(subsystem_allocator_t* allocator_, gpu_buffer_manager_t* static_vbo_manager_, linear_gpu_buffer_manager_t* dynamic_vbo_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, point_mesh_render_resource_t** out_render_resource_);
static void point_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, point_mesh_render_resource_t* render_resource_);
static renderer_frontend_result_t point_mesh_static_vao_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, gpu_buffer_manager_t* vbo_manager_);
static renderer_frontend_result_t point_mesh_dynamic_vao_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, linear_gpu_buffer_manager_t* vbo_manager_);

static renderer_frontend_result_t ui_mesh_render_resource_create(subsystem_allocator_t* allocator_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, ui_mesh_render_resource_t** out_render_resource_);
static void ui_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, ui_mesh_render_resource_t* render_resource_);
static renderer_frontend_result_t ui_mesh_shader_attribute_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_);

static renderer_frontend_result_t untextured_mesh_render_resource_create(subsystem_allocator_t* allocator_, point_normal_geometry_resource_manager_t* resource_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, untextured_mesh_render_resource_t** out_render_resource_);
static void untextured_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, untextured_mesh_render_resource_t* render_resource_);
static renderer_frontend_result_t untextured_mesh_shader_attribute_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, point_normal_geometry_resource_manager_t* resource_manager_);
static renderer_frontend_result_t point_normal_geometry_import_or_acquire(point_normal_geometry_resource_manager_t* resource_manager_, const point_normal_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_);
static renderer_frontend_result_t phong_material_import_or_acquire(phong_material_registry_t* registry_, const phong_material_import_config_t* import_config_, uint16_t* out_material_id_);

static renderer_frontend_result_t ui_text_mesh_render_resource_create(subsystem_allocator_t* allocator_, gpu_buffer_manager_t* static_vbo_manager_, linear_gpu_buffer_manager_t* dynamic_vbo_manager_, linear_gpu_buffer_manager_t* ebo_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, ui_text_mesh_render_resource_t** out_render_resource_);
static void ui_text_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, ui_text_mesh_render_resource_t* render_resource_);
static renderer_frontend_result_t ui_text_mesh_static_vao_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, gpu_buffer_manager_t* vbo_manager_, linear_gpu_buffer_manager_t* ebo_manager_);
static renderer_frontend_result_t ui_text_mesh_dynamic_vao_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, linear_gpu_buffer_manager_t* vbo_manager_, linear_gpu_buffer_manager_t* ebo_manager_);

// Validators.
static bool resource_registries_is_valid(const resource_registries_t* registry_);
static bool gpu_buffer_managers_is_valid(const gpu_buffer_managers_t* buffer_managers_);
static bool line_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const line_mesh_render_resource_t* render_resource_);
static bool point_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const point_mesh_render_resource_t* render_resource_);
static bool ui_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const ui_mesh_render_resource_t* render_resource_);
static bool untextured_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const untextured_mesh_render_resource_t* render_resource_);
static bool ui_text_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const ui_text_mesh_render_resource_t* render_resource_);

static void gpu_buffer_statuses_update(renderer_frontend_t* renderer_frontend_);
static void gpu_buffer_status_get(const gpu_buffer_manager_t* buffer_manager_, size_t bytes_per_element_, gpu_buffer_status_t* out_status_);
static void linear_gpu_buffer_status_get(const linear_gpu_buffer_manager_t* buffer_manager_, size_t bytes_per_element_, linear_gpu_buffer_status_t* out_status_);

static void gpu_buffer_status_print(const char* name_, const char* element_unit_, const gpu_buffer_status_t* status_);
static void linear_gpu_buffer_status_print(const char* name_, const char* element_unit_, const linear_gpu_buffer_status_t* status_);
static void usage_print(const char* name_, const char* unit_, size_t value_, size_t capacity_);

renderer_frontend_result_t renderer_frontend_create(const renderer_frontend_config_t* config_, subsystem_allocator_t* allocator_, const char* executable_directory_, const char* shader_dir_, renderer_frontend_t** out_renderer_frontend_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    subsystem_allocator_rollback_point_t rollback_point = { 0 };
    renderer_frontend_t* tmp_renderer_frontend = NULL;
    renderer_backend_context_t* tmp_renderer_backend = NULL;

    line_mesh_render_resource_t* tmp_line_mesh_render_resource = NULL;
    point_mesh_render_resource_t* tmp_point_mesh_render_resource = NULL;
    ui_mesh_render_resource_t* tmp_ui_mesh_render_resource = NULL;
    untextured_mesh_render_resource_t* tmp_untextured_mesh_render_resource = NULL;
    ui_text_mesh_render_resource_t* tmp_ui_text_mesh_render_resource = NULL;
    resource_registries_t* tmp_registries = NULL;
    gpu_buffer_managers_t* tmp_gpu_buffer_managers = NULL;

    line_geometry_resource_manager_t* tmp_line_geometry_resource_manager = NULL;
    point_normal_geometry_resource_manager_t* tmp_point_normal_geometry_resource_manager = NULL;
    phong_material_registry_t* tmp_phong_material_registry = NULL;

    bool rollback_point_created = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(executable_directory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(shader_dir_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_renderer_frontend_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    // Prepare.
    ret_subsystem_allocator = subsystem_allocator_rollback_point_get(allocator_, &rollback_point);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("renderer_frontend_create(%s) - subsystem_allocator_rollback_point_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    rollback_point_created = true;

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(renderer_frontend_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_renderer_frontend);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("renderer_frontend_create(%s) - Failed to allocate renderer_frontend_t instance.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_create(allocator_, &tmp_renderer_backend);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_create(%s) - Failed to create renderer backend.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = resource_managers_create(tmp_renderer_backend, allocator_, config_, &tmp_line_geometry_resource_manager, &tmp_point_normal_geometry_resource_manager);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_create(%s) - resource_managers_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = phong_material_registry_create(config_->registry_config.max_phong_material_count, allocator_, &tmp_phong_material_registry);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_create(%s) - phong_material_registry_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = gpu_buffer_managers_create(allocator_, &config_->gpu_buffer_config, tmp_renderer_backend, &tmp_gpu_buffer_managers);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_create(%s) - gpu_buffer_managers_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = line_mesh_render_resource_create(allocator_, tmp_line_geometry_resource_manager, tmp_renderer_backend, executable_directory_, shader_dir_, &tmp_line_mesh_render_resource);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_create(%s) - line_mesh_render_resource_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = point_mesh_render_resource_create(allocator_, tmp_gpu_buffer_managers->point_mesh_static_vbo_manager, tmp_gpu_buffer_managers->point_mesh_dynamic_vbo_manager, tmp_renderer_backend, executable_directory_, shader_dir_, &tmp_point_mesh_render_resource);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_create(%s) - point_mesh_render_resource_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = ui_mesh_render_resource_create(allocator_, tmp_gpu_buffer_managers->ui_mesh_vbo_manager, tmp_gpu_buffer_managers->ui_mesh_ebo_manager, tmp_renderer_backend, executable_directory_, shader_dir_, &tmp_ui_mesh_render_resource);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_create(%s) - ui_mesh_render_resource_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = untextured_mesh_render_resource_create(allocator_, tmp_point_normal_geometry_resource_manager, tmp_renderer_backend, executable_directory_, shader_dir_, &tmp_untextured_mesh_render_resource);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_create(%s) - untextured_mesh_render_resource_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = ui_text_mesh_render_resource_create(allocator_, tmp_gpu_buffer_managers->ui_text_mesh_static_vbo_manager, tmp_gpu_buffer_managers->ui_text_mesh_dynamic_vbo_manager, tmp_gpu_buffer_managers->ui_text_mesh_ebo_manager, tmp_renderer_backend, executable_directory_, shader_dir_, &tmp_ui_text_mesh_render_resource);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_create(%s) - ui_text_mesh_render_resource_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = resource_registries_create(allocator_, &config_->registry_config, &tmp_registries);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_create(%s) - resource_registries_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    tmp_renderer_frontend->renderer_backend_context = tmp_renderer_backend;
    tmp_renderer_frontend->line_mesh_render_resource = tmp_line_mesh_render_resource;
    tmp_renderer_frontend->point_mesh_render_resource = tmp_point_mesh_render_resource;
    tmp_renderer_frontend->ui_mesh_render_resource = tmp_ui_mesh_render_resource;
    tmp_renderer_frontend->untextured_mesh_render_resource = tmp_untextured_mesh_render_resource;
    tmp_renderer_frontend->ui_text_mesh_render_resource = tmp_ui_text_mesh_render_resource;
    tmp_renderer_frontend->resource_registries = tmp_registries;
    tmp_renderer_frontend->gpu_buffer_managers = tmp_gpu_buffer_managers;
    tmp_renderer_frontend->line_geometry_resource_manager = tmp_line_geometry_resource_manager;
    tmp_renderer_frontend->point_normal_geometry_resource_manager = tmp_point_normal_geometry_resource_manager;
    tmp_renderer_frontend->phong_material_registry = tmp_phong_material_registry;

    tmp_renderer_backend = NULL;
    tmp_line_mesh_render_resource = NULL;
    tmp_point_mesh_render_resource = NULL;
    tmp_ui_mesh_render_resource = NULL;
    tmp_untextured_mesh_render_resource = NULL;
    tmp_ui_text_mesh_render_resource = NULL;
    tmp_registries = NULL;
    tmp_gpu_buffer_managers = NULL;
    tmp_line_geometry_resource_manager = NULL;
    tmp_point_normal_geometry_resource_manager = NULL;
    tmp_phong_material_registry = NULL;

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!renderer_frontend_is_valid(tmp_renderer_frontend)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_frontend_create(%s) - Result validation failed for 'tmp_renderer_frontend'.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_renderer_frontend_ = tmp_renderer_frontend;
    tmp_renderer_frontend = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }

    if(NULL != tmp_line_mesh_render_resource && NULL != tmp_renderer_backend) {
        line_mesh_render_resource_deinitialize(tmp_renderer_backend, tmp_line_mesh_render_resource);
    }
    if(NULL != tmp_point_mesh_render_resource && NULL != tmp_renderer_backend) {
        point_mesh_render_resource_deinitialize(tmp_renderer_backend, tmp_point_mesh_render_resource);
    }
    if(NULL != tmp_ui_mesh_render_resource && NULL != tmp_renderer_backend) {
        ui_mesh_render_resource_deinitialize(tmp_renderer_backend, tmp_ui_mesh_render_resource);
    }
    if(NULL != tmp_untextured_mesh_render_resource && NULL != tmp_renderer_backend) {
        untextured_mesh_render_resource_deinitialize(tmp_renderer_backend, tmp_untextured_mesh_render_resource);
    }
    if(NULL != tmp_ui_text_mesh_render_resource && NULL != tmp_renderer_backend) {
        ui_text_mesh_render_resource_deinitialize(tmp_renderer_backend, tmp_ui_text_mesh_render_resource);
    }
    if(NULL != tmp_gpu_buffer_managers) {
        gpu_buffer_managers_deinitialize(tmp_gpu_buffer_managers);
    }
    if(NULL != tmp_phong_material_registry) {
        phong_material_registry_deinitialize(tmp_phong_material_registry);
    }
    if(NULL != tmp_point_normal_geometry_resource_manager) {
        if(RESOURCE_PIPELINE_SUCCESS != point_normal_geometry_resource_manager_deinitialize(tmp_point_normal_geometry_resource_manager)) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_create(%s) - point_normal_geometry_resource_manager_deinitialize failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_line_geometry_resource_manager) {
        if(RESOURCE_PIPELINE_SUCCESS != line_geometry_resource_manager_deinitialize(tmp_line_geometry_resource_manager)) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_create(%s) - line_geometry_resource_manager_deinitialize failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_renderer_backend) {
        renderer_backend_deinitialize(tmp_renderer_backend);
    }

    if(rollback_point_created) {
        ret_subsystem_allocator = subsystem_allocator_rollback(allocator_, &rollback_point);
        if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_create(%s) - subsystem_allocator rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

void renderer_frontend_deinitialize(renderer_frontend_t* renderer_frontend_) {
    if(NULL == renderer_frontend_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!renderer_frontend_is_valid(renderer_frontend_)) {
        ERROR_MESSAGE("renderer_frontend_deinitialize(%s) - Precondition validation failed for renderer_frontend_''.", renderer_frontend_result_to_str(RENDERER_FRONTEND_DATA_CORRUPTED));
        return;
    }
#endif

    resource_registries_deinitialize(renderer_frontend_);
    if(NULL != renderer_frontend_->line_mesh_render_resource && NULL != renderer_frontend_->renderer_backend_context) {
        line_mesh_render_resource_deinitialize(renderer_frontend_->renderer_backend_context, renderer_frontend_->line_mesh_render_resource);
    }
    if(NULL != renderer_frontend_->point_mesh_render_resource && NULL != renderer_frontend_->renderer_backend_context) {
        point_mesh_render_resource_deinitialize(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource);
    }
    if(NULL != renderer_frontend_->ui_mesh_render_resource && NULL != renderer_frontend_->renderer_backend_context) {
        ui_mesh_render_resource_deinitialize(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource);
    }
    if(NULL != renderer_frontend_->untextured_mesh_render_resource && NULL != renderer_frontend_->renderer_backend_context) {
        untextured_mesh_render_resource_deinitialize(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource);
    }
    if(NULL != renderer_frontend_->ui_text_mesh_render_resource && NULL != renderer_frontend_->renderer_backend_context) {
        ui_text_mesh_render_resource_deinitialize(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource);
    }
    if(NULL != renderer_frontend_->gpu_buffer_managers) {
        gpu_buffer_managers_deinitialize(renderer_frontend_->gpu_buffer_managers);
    }
    if(NULL != renderer_frontend_->phong_material_registry) {
        phong_material_registry_deinitialize(renderer_frontend_->phong_material_registry);
    }
    if(RENDERER_FRONTEND_SUCCESS != resource_managers_deinitialize(renderer_frontend_)) {
        ERROR_MESSAGE("renderer_frontend_deinitialize(%s) - resource_managers_deinitialize failed.", renderer_frontend_result_to_str(RENDERER_FRONTEND_DATA_CORRUPTED));
        return;
    }
    if(NULL != renderer_frontend_->renderer_backend_context) {
        renderer_backend_deinitialize(renderer_frontend_->renderer_backend_context);
    }
}

renderer_frontend_result_t renderer_frontend_draw_packet(render_packet_t* render_packet_, renderer_frontend_t* renderer_frontend_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    render_packet_result_t ret_render_packet = RENDER_PACKET_INVALID_ARGUMENT;

    bool line_mesh_read_completed = false;
    bool point_mesh_read_completed = false;
    bool ui_mesh_read_completed = false;
    bool untextured_mesh_read_completed = false;

    line_mesh_t tmp_line_mesh = { 0 };
    static_point_mesh_t tmp_point_mesh = { 0 };
    ui_mesh_t tmp_ui_mesh = { 0 };
    untextured_mesh_t tmp_untextured_mesh = { 0 };

    mat4x4f_t tmp_model_matrix = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(render_packet_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!renderer_frontend_is_valid(renderer_frontend_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - Precondition validation failed for 'renderer_frontend_'.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Line mesh.
    while(!line_mesh_read_completed) {
        ret_render_packet = render_packet_line_mesh_read_state_completed(render_packet_, &line_mesh_read_completed);
        if(RENDER_PACKET_SUCCESS != ret_render_packet) {
            ret = renderer_frontend_result_convert_render_packet(ret_render_packet);
            ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - render_packet_line_mesh_read_state_completed failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        if(!line_mesh_read_completed) {
            if(!render_packet_line_mesh_read_next(render_packet_, &tmp_line_mesh, &tmp_model_matrix)) {
                ret = RENDERER_FRONTEND_DATA_CORRUPTED;
                ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - render_packet_line_mesh_read_next failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            ret = renderer_frontend_line_mesh_draw(renderer_frontend_, &tmp_line_mesh, &tmp_model_matrix);
            if(RENDERER_FRONTEND_SUCCESS != ret) {
                ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - renderer_frontend_line_mesh_draw failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        }
    }

    // Point mesh.
    while(!point_mesh_read_completed) {
        ret_render_packet = render_packet_point_mesh_read_state_completed(render_packet_, &point_mesh_read_completed);
        if(RENDER_PACKET_SUCCESS != ret_render_packet) {
            ret = renderer_frontend_result_convert_render_packet(ret_render_packet);
            ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - render_packet_point_mesh_read_state_completed failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        if(!point_mesh_read_completed) {
            if(!render_packet_point_mesh_read_next(render_packet_, &tmp_point_mesh, &tmp_model_matrix)) {
                ret = RENDERER_FRONTEND_DATA_CORRUPTED;
                ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - render_packet_point_mesh_read_next failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            ret = renderer_frontend_static_point_mesh_draw(renderer_frontend_, &tmp_point_mesh, &tmp_model_matrix);
            if(RENDERER_FRONTEND_SUCCESS != ret) {
                ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - renderer_frontend_static_point_mesh_draw failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        }
    }

    // UI mesh.
    while(!ui_mesh_read_completed) {
        ret_render_packet = render_packet_ui_mesh_read_state_completed(render_packet_, &ui_mesh_read_completed);
        if(RENDER_PACKET_SUCCESS != ret_render_packet) {
            ret = renderer_frontend_result_convert_render_packet(ret_render_packet);
            ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - render_packet_ui_mesh_read_state_completed failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        if(!ui_mesh_read_completed) {
            if(!render_packet_ui_mesh_read_next(render_packet_, &tmp_ui_mesh, &tmp_model_matrix)) {
                ret = RENDERER_FRONTEND_DATA_CORRUPTED;
                ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - render_packet_ui_mesh_read_next failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            ret = renderer_frontend_ui_mesh_draw(renderer_frontend_, &tmp_ui_mesh, &tmp_model_matrix);
            if(RENDERER_FRONTEND_SUCCESS != ret) {
                ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - renderer_frontend_ui_mesh_draw failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        }
    }

    // Untextured mesh.
    while(!untextured_mesh_read_completed) {
        ret_render_packet = render_packet_untextured_mesh_read_state_completed(render_packet_, &untextured_mesh_read_completed);
        if(RENDER_PACKET_SUCCESS != ret_render_packet) {
            ret = renderer_frontend_result_convert_render_packet(ret_render_packet);
            ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - render_packet_untextured_mesh_read_state_completed failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }

        if(!untextured_mesh_read_completed) {
            if(!render_packet_untextured_mesh_read_next(render_packet_, &tmp_untextured_mesh, &tmp_model_matrix)) {
                ret = RENDERER_FRONTEND_DATA_CORRUPTED;
                ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - render_packet_untextured_mesh_read_next failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            ret = renderer_frontend_untextured_mesh_draw(renderer_frontend_, &tmp_untextured_mesh, &tmp_model_matrix);
            if(RENDERER_FRONTEND_SUCCESS != ret) {
                ERROR_MESSAGE("renderer_frontend_draw_packet(%s) - renderer_frontend_untextured_mesh_draw failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        }
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

void renderer_frontend_depth_test_set(renderer_frontend_t* renderer_frontend_, bool enable_) {
    if(NULL == renderer_frontend_ || NULL == renderer_frontend_->renderer_backend_context) {
        return;
    }
    renderer_backend_depth_test_set(renderer_frontend_->renderer_backend_context, enable_);
}

void renderer_frontend_blend_set(renderer_frontend_t* renderer_frontend_, bool enable_) {
    if(NULL == renderer_frontend_ || NULL == renderer_frontend_->renderer_backend_context) {
        return;
    }
    renderer_backend_blend_set(renderer_frontend_->renderer_backend_context, enable_);
}

renderer_frontend_result_t renderer_frontend_viewport_set(renderer_frontend_t* renderer_frontend_, int32_t x_, int32_t y_, int32_t framebuffer_width_, int32_t framebuffer_height_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if(NULL == renderer_frontend_->renderer_backend_context) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_frontend_viewport_set(%s) - Provided renderer_frontend_ is corrupted.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_viewport_set(renderer_frontend_->renderer_backend_context, x_, y_, framebuffer_width_, framebuffer_height_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_viewport_set(%s) - renderer_backend_viewport_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

void renderer_frontend_framebuffer_clear(renderer_frontend_t* renderer_frontend_, uint32_t mask_) {
    if(NULL == renderer_frontend_ || NULL == renderer_frontend_->renderer_backend_context) {
        return;
    }
    renderer_backend_framebuffer_clear(renderer_frontend_->renderer_backend_context, mask_);
}

// TODO: 削除
renderer_frontend_result_t renderer_frontend_draw_arrays(renderer_frontend_t* renderer_frontend_, rendering_primitive_t primitive_, const draw_range_t* draw_range_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if(NULL == renderer_frontend_->renderer_backend_context) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_frontend_draw_arrays(%s) - Provided renderer_frontend_ is corrupted.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_draw_arrays(renderer_frontend_->renderer_backend_context, primitive_, draw_range_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_draw_arrays(%s) - renderer_backend_draw_arrays failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_draw(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_, const mat4x4f_t* model_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    const phong_material_t* material = NULL;

    draw_range_t draw_range = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    material = phong_material_registry_material_get(renderer_frontend_->phong_material_registry, mesh_->material_id);
    if(NULL == material) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_draw(%s) - phong_material_registry_material_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = point_normal_geometry_resource_manager_draw_range_get(renderer_frontend_->point_normal_geometry_resource_manager, mesh_->geometry_id, &draw_range);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_draw(%s) - point_normal_geometry_resource_manager_draw_range_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = untextured_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_draw(%s) - untextured_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = untextured_mesh_shader_material_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader, material);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_draw(%s) - untextured_mesh_shader_material_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = untextured_mesh_shader_model_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader, model_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_draw(%s) - untextured_mesh_shader_model_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_bind(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_draw(%s) - renderer_backend_vao_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_draw_arrays(renderer_frontend_->renderer_backend_context, RENDERING_PRIMITIVE_TRIANGLES, &draw_range);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_draw(%s) - renderer_backend_draw_arrays failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_, const directional_light_t* directional_light_, const ambient_light_t* ambient_light_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;

    vec3f_t view_light_direction = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(view_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(projection_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(directional_light_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ambient_light_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_shader = untextured_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_render_update(%s) - untextured_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = untextured_mesh_shader_projection_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader, projection_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_render_update(%s) - untextured_mesh_shader_projection_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = untextured_mesh_shader_view_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader, view_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_render_update(%s) - untextured_mesh_shader_view_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    view_light_direction = mat4f_transform_direction(view_matrix_, directional_light_->direction);
    ret_shader = untextured_mesh_shader_directional_light_direction_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader, view_light_direction);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_render_update(%s) - untextured_mesh_shader_directional_light_direction_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = untextured_mesh_shader_directional_light_color_intensity_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader, directional_light_->color, directional_light_->intensity);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_render_update(%s) - untextured_mesh_shader_directional_light_color_intensity_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = untextured_mesh_shader_ambient_light_color_intensity_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource->shader, ambient_light_->color, ambient_light_->intensity);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_render_update(%s) - untextured_mesh_shader_ambient_light_color_intensity_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_import(renderer_frontend_t* renderer_frontend_, const point_normal_geometry_import_config_t* geometry_config_, const phong_material_import_config_t* material_config_, untextured_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    untextured_mesh_t tmp_mesh = { 0 };
    bool geometry_acquired = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(material_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret = point_normal_geometry_import_or_acquire(renderer_frontend_->point_normal_geometry_resource_manager, geometry_config_, &tmp_mesh.geometry_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_import(%s) - point_normal_geometry_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_acquired = true;

    ret = phong_material_import_or_acquire(renderer_frontend_->phong_material_registry, material_config_, &tmp_mesh.material_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_import(%s) - phong_material_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(geometry_acquired) {
        ret_resource_pipeline = point_normal_geometry_resource_manager_resource_release(renderer_frontend_->point_normal_geometry_resource_manager, tmp_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_untextured_mesh_import(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
        }
    }

    return ret;
}

static renderer_frontend_result_t point_normal_geometry_import_or_acquire(point_normal_geometry_resource_manager_t* resource_manager_, const point_normal_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    size_t tmp_vertex_count = 0;
    point_normal_vertex_t* tmp_vertices = NULL;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_exists(resource_manager_, choco_string_c_str(import_config_->resource_name), &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - point_normal_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_pipeline = point_normal_geometry_resource_manager_resource_acquire(resource_manager_, choco_string_c_str(import_config_->resource_name), &tmp_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - point_normal_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_VERTICES == import_config_->source_type) {
            ret_resource_pipeline = point_normal_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), import_config_->source.vertices.vertices, import_config_->source.vertices.vertex_count, import_config_->create_aabb, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - point_normal_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        } else if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            ret_loader = stl_ascii_loader_load(choco_string_c_str(import_config_->source.file.file_fullpath), &tmp_vertex_count, &tmp_vertices);
            if(LOADER_SUCCESS != ret_loader) {
                ret = renderer_frontend_result_convert_loader(ret_loader);
                ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - stl_ascii_loader_load failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            ret_resource_pipeline = point_normal_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), tmp_vertices, tmp_vertex_count, import_config_->create_aabb, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - point_normal_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            stl_ascii_loader_vertices_destroy(&tmp_vertices);
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_vertices) {
        stl_ascii_loader_vertices_destroy(&tmp_vertices);
    }
    return ret;
}

static renderer_frontend_result_t phong_material_import_or_acquire(phong_material_registry_t* registry_, const phong_material_import_config_t* import_config_, uint16_t* out_material_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;

    phong_material_config_t material_config = { 0 };
    phong_material_t material = { 0 };

    bool exists = false;
    uint16_t tmp_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_material_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!phong_material_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("phong_material_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_registry = phong_material_registry_exists(registry_, choco_string_c_str(import_config_->resource_name), &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("phong_material_import_or_acquire(%s) - phong_material_registry_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = phong_material_registry_acquire(registry_, choco_string_c_str(import_config_->resource_name), &tmp_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("phong_material_import_or_acquire(%s) - phong_material_registry_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            // TODO: phong_material_loader_loadへの変更を検討する
            ret_loader = phong_material_config_loader_load(choco_string_c_str(import_config_->source.file.file_fullpath), &material_config);
            if(LOADER_SUCCESS != ret_loader) {
                ret = renderer_frontend_result_convert_loader(ret_loader);
                ERROR_MESSAGE("phong_material_import_or_acquire(%s) - phong_material_config_loader_load failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            material.ambient = material_config.ambient;
            material.diffuse = material_config.diffuse;
            material.specular = material_config.specular;
            material.shininess = material_config.shininess;
        } else if(RESOURCE_IMPORT_SOURCE_MATERIAL == import_config_->source_type) {
            material = import_config_->source.material.material;
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("phong_material_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_resource_registry = phong_material_registry_register(registry_, choco_string_c_str(import_config_->resource_name), &material, &tmp_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("phong_material_import_or_acquire(%s) - phong_material_registry_register failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_material_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* geometry_resource_name_, const char* material_resource_name_, untextured_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    untextured_mesh_t tmp_mesh = { 0 };
    bool geometry_acquired = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(material_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_acquire(renderer_frontend_->point_normal_geometry_resource_manager, geometry_resource_name_, &tmp_mesh.geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_acquire(%s) - point_normal_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_acquired = true;

    ret_resource_registry = phong_material_registry_acquire(renderer_frontend_->phong_material_registry, material_resource_name_, &tmp_mesh.material_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_acquire(%s) - phong_material_registry_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(geometry_acquired) {
        ret_resource_pipeline = point_normal_geometry_resource_manager_resource_release(renderer_frontend_->point_normal_geometry_resource_manager, tmp_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_untextured_mesh_acquire(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
        }
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_point_normal_geometry_resource_exists(renderer_frontend_t* renderer_frontend_, const char* resource_name_, bool* out_exists_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_exists(renderer_frontend_->point_normal_geometry_resource_manager, resource_name_, &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_point_normal_geometry_resource_exists(%s) - point_normal_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_exists_ = exists;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_release(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool geometry_exists = false;
    bool material_exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    // Preflight.
    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_exists_by_id(renderer_frontend_->point_normal_geometry_resource_manager, mesh_->geometry_id, &geometry_exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - point_normal_geometry_resource_manager_resource_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_registry = phong_material_registry_exists_by_id(renderer_frontend_->phong_material_registry, mesh_->material_id, &material_exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - phong_material_registry_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!geometry_exists || !material_exists) {
        ret = RENDERER_FRONTEND_BAD_OPERATION;
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - Provided mesh_ is not registered.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_release(renderer_frontend_->point_normal_geometry_resource_manager, mesh_->geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED; // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - point_normal_geometry_resource_manager_resource_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = phong_material_registry_release(renderer_frontend_->phong_material_registry, mesh_->material_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;  // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - phong_material_registry_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_point_normal_geometry_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_, aabb_3d_t* out_aabb_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    aabb_3d_t tmp_aabb = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = point_normal_geometry_resource_manager_local_aabb_get(renderer_frontend_->point_normal_geometry_resource_manager, mesh_->geometry_id, &tmp_aabb);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_point_normal_geometry_local_aabb_get(%s) - point_normal_geometry_resource_manager_local_aabb_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_ = tmp_aabb;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_line_mesh_draw(renderer_frontend_t* renderer_frontend_, const line_mesh_t* mesh_, const mat4x4f_t* model_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    draw_range_t draw_range = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = line_geometry_resource_manager_draw_range_get(renderer_frontend_->line_geometry_resource_manager, mesh_->geometry_id, &draw_range);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_line_mesh_draw(%s) - line_geometry_resource_manager_draw_range_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = line_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->line_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_line_mesh_draw(%s) - line_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = line_mesh_shader_model_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->line_mesh_render_resource->shader, model_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_line_mesh_draw(%s) - line_mesh_shader_model_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_bind(renderer_frontend_->renderer_backend_context, renderer_frontend_->line_mesh_render_resource->vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_line_mesh_draw(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_draw_arrays(renderer_frontend_->renderer_backend_context, RENDERING_PRIMITIVE_LINES, &draw_range);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_line_mesh_draw(%s) - renderer_backend_draw_arrays failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_line_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(view_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(projection_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_shader = line_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->line_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_line_mesh_render_update(%s) - line_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = line_mesh_shader_projection_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->line_mesh_render_resource->shader, projection_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_line_mesh_render_update(%s) - line_mesh_shader_projection_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = line_mesh_shader_view_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->line_mesh_render_resource->shader, view_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_line_mesh_render_update(%s) - line_mesh_shader_view_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_line_mesh_import(renderer_frontend_t* renderer_frontend_, const line_geometry_import_config_t* geometry_config_, line_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    line_mesh_t tmp_mesh = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret = line_geometry_import_or_acquire(renderer_frontend_->line_geometry_resource_manager, geometry_config_, &tmp_mesh.geometry_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_line_mesh_import(%s) - line_geometry_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_line_mesh_create(renderer_frontend_t* renderer_frontend_, const char* resource_name_, const line_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, line_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = line_geometry_resource_manager_resource_import(renderer_frontend_->line_geometry_resource_manager, resource_name_, vertices_, vertex_count_, create_aabb_, &tmp_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_line_mesh_create(%s) - line_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    out_mesh_->geometry_id = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_line_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* resource_name_, line_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = line_geometry_resource_manager_resource_acquire(renderer_frontend_->line_geometry_resource_manager, resource_name_, &tmp_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_line_mesh_acquire(%s) - line_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    out_mesh_->geometry_id = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_line_geometry_resource_exists(renderer_frontend_t* renderer_frontend_, const char* resource_name_, bool* out_exists_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = line_geometry_resource_manager_resource_exists(renderer_frontend_->line_geometry_resource_manager, resource_name_, &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_line_geometry_resource_exists(%s) - line_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_exists_ = exists;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_line_mesh_release(renderer_frontend_t* renderer_frontend_, const line_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = line_geometry_resource_manager_resource_release(renderer_frontend_->line_geometry_resource_manager, mesh_->geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_line_mesh_release(%s) - line_geometry_resource_manager_resource_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_point_mesh_draw(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_, const mat4x4f_t* model_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    const draw_range_t* draw_range = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    draw_range = point_mesh_geometry_registry_draw_range_get(renderer_frontend_->resource_registries->point_mesh_geometry_registry, mesh_->geometry_id);
    if(NULL == draw_range) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_draw(%s) - point_mesh_geometry_registry_draw_range_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = point_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_draw(%s) - point_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = point_mesh_shader_model_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->shader, model_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_draw(%s) - point_mesh_shader_model_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_bind(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->static_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_draw(%s) - renderer_backend_vao_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_draw_arrays(renderer_frontend_->renderer_backend_context, RENDERING_PRIMITIVE_POINTS, draw_range);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_draw(%s) - renderer_backend_draw_arrays failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_draw(renderer_frontend_t* renderer_frontend_, const dynamic_point_mesh_t* mesh_, const mat4x4f_t* model_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    size_t byte_offset = 0;
    size_t byte_size = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if(0 == mesh_->range.count) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_draw(%s) - Provided mesh_->range.count is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(mesh_->range.first, sizeof(point_vertex_t), &byte_offset)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_draw(%s) - range overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(mesh_->range.count, sizeof(point_vertex_t), &byte_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_draw(%s) - range overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!linear_gpu_buffer_manager_is_in_range(renderer_frontend_->gpu_buffer_managers->point_mesh_dynamic_vbo_manager, byte_offset, byte_size)) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_draw(%s) - GPU Buffer Range is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = point_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_draw(%s) - point_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = point_mesh_shader_model_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->shader, model_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_draw(%s) - point_mesh_shader_model_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_bind(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->dynamic_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_draw(%s) - renderer_backend_vao_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_draw_arrays(renderer_frontend_->renderer_backend_context, RENDERING_PRIMITIVE_POINTS, &mesh_->range);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_draw(%s) - renderer_backend_draw_arrays failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_point_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(view_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(projection_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_shader = point_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_point_mesh_render_update(%s) - point_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = point_mesh_shader_projection_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->shader, projection_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_point_mesh_render_update(%s) - point_mesh_shader_projection_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = point_mesh_shader_view_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource->shader, view_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_point_mesh_render_update(%s) - point_mesh_shader_view_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_point_mesh_import_from_vertices(renderer_frontend_t* renderer_frontend_, const char* resource_name_, const point_vertex_t* vertices_, size_t vertex_count_, static_point_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = point_mesh_geometry_pipeline_import_from_vertices(renderer_frontend_->gpu_buffer_managers->point_mesh_static_vbo_manager, renderer_frontend_->resource_registries->point_mesh_geometry_registry, resource_name_, vertices_, vertex_count_, &tmp_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_import_from_vertices(%s) - point_mesh_geometry_pipeline_import_from_vertices failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    out_mesh_->geometry_id = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_import_from_vertices(renderer_frontend_t* renderer_frontend_, const point_vertex_t* vertices_, size_t vertex_count_, dynamic_point_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    dynamic_point_mesh_t tmp_mesh = { 0 };
    size_t offset = 0;
    size_t write_size = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    if(!size_mul_checked(sizeof(point_vertex_t), vertex_count_, &write_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_import_from_vertices(%s) - VBO write size overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_buffer_manager = linear_gpu_buffer_manager_write(renderer_frontend_->gpu_buffer_managers->point_mesh_dynamic_vbo_manager, write_size, (const void*)vertices_, &offset);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_import_from_vertices(%s) - linear_gpu_buffer_manager_write failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    tmp_mesh.range.first = offset / sizeof(point_vertex_t);
    tmp_mesh.range.count = vertex_count_;

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_point_mesh_release(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = point_mesh_geometry_pipeline_release(renderer_frontend_->gpu_buffer_managers->point_mesh_static_vbo_manager, renderer_frontend_->resource_registries->point_mesh_geometry_registry, mesh_->geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_release(%s) - point_mesh_geometry_pipeline_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_vbo_reset(renderer_frontend_t* renderer_frontend_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_buffer_manager = linear_gpu_buffer_manager_reset(renderer_frontend_->gpu_buffer_managers->point_mesh_dynamic_vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_vbo_reset(%s) - linear_gpu_buffer_manager_reset failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_mesh_draw(renderer_frontend_t* renderer_frontend_, const ui_mesh_t* mesh_, const mat4x4f_t* model_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    draw_range_t vertex_range = { 0 };
    draw_range_t index_range = { 0 };
    const texture_resource_t* texture_resource = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_registry = ui_mesh_geometry_registry_draw_range_get(renderer_frontend_->resource_registries->ui_mesh_geometry_registry, mesh_->geometry_id, &vertex_range, &index_range);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - ui_mesh_geometry_registry_draw_range_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - ui_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_mesh_shader_model_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader, model_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - ui_mesh_shader_model_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_bind(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - renderer_backend_vao_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    texture_resource = texture_registry_resource_get(renderer_frontend_->resource_registries->texture_registry, mesh_->texture_id);
    if(NULL == texture_resource) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - texture_registry_resource_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_texture = texture_resource_bind(texture_resource, TEXTURE_UNIT_DIFFUSE);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = renderer_frontend_result_convert_texture(ret_texture);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - texture_resource_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_draw_elements(renderer_frontend_->renderer_backend_context, RENDERING_PRIMITIVE_TRIANGLES, INDEX_TYPE_U16, &vertex_range, &index_range);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_draw(%s) - renderer_backend_draw_elements failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(view_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(projection_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_shader = ui_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_render_update(%s) - ui_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_mesh_shader_projection_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader, projection_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_render_update(%s) - ui_mesh_shader_projection_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_mesh_shader_view_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource->shader, view_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_render_update(%s) - ui_mesh_shader_view_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_mesh_import_from_file(renderer_frontend_t* renderer_frontend_, const ui_mesh_config_t* config_, const char* asset_root_path_, ui_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    fs_path_t* fs_path = NULL;
    uint16_t tmp_geometry_id = 0;
    uint16_t tmp_texture_id = 0;

    bool geometry_imported = false;
    bool texture_imported = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if('\0' == asset_root_path_[0]) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_file(%s) - Provided asset root path is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_fs_path = fs_path_create(&fs_path, asset_root_path_, config_->geometry_subdirectory, config_->geometry_resource_name, config_->geometry_extension);
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_file(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_pipeline = ui_mesh_geometry_pipeline_import_from_file(renderer_frontend_->gpu_buffer_managers->ui_mesh_vbo_manager, renderer_frontend_->gpu_buffer_managers->ui_mesh_ebo_manager, renderer_frontend_->resource_registries->ui_mesh_geometry_registry, config_->geometry_resource_name, fs_path_fullpath_get(fs_path), &tmp_geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_file(%s) - ui_mesh_geometry_pipeline_import_from_file failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    fs_path_destroy(&fs_path);
    geometry_imported = true;

    // texture
    ret_fs_path = fs_path_create(&fs_path, asset_root_path_, config_->texture_subdirectory, config_->texture_resource_name, config_->texture_extension);
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_file(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_pipeline = texture_pipeline_import_from_bmp(renderer_frontend_->renderer_backend_context, renderer_frontend_->resource_registries->texture_registry, config_->texture_resource_name, fs_path_fullpath_get(fs_path), &tmp_texture_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_file(%s) - texture_pipeline_import_from_bmp failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    fs_path_destroy(&fs_path);
    texture_imported = true;

    out_mesh_->geometry_id = tmp_geometry_id;
    out_mesh_->texture_id = tmp_texture_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != fs_path) {
        fs_path_destroy(&fs_path);
    }
    if(geometry_imported) {
        ret_resource_pipeline = ui_mesh_geometry_pipeline_release(renderer_frontend_->gpu_buffer_managers->ui_mesh_vbo_manager, renderer_frontend_->gpu_buffer_managers->ui_mesh_ebo_manager, renderer_frontend_->resource_registries->ui_mesh_geometry_registry, tmp_geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_file(%s) - ui_mesh_geometry_pipeline_release failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(texture_imported) {
        ret_resource_pipeline = texture_pipeline_release(renderer_frontend_->resource_registries->texture_registry, tmp_texture_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_file(%s) - texture_pipeline_release failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_mesh_import_from_solid_color(renderer_frontend_t* renderer_frontend_, const ui_mesh_config_t* config_, const char* asset_root_path_, uint8_t red_, uint8_t green_, uint8_t blue_, ui_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    fs_path_t* fs_path = NULL;
    uint16_t tmp_geometry_id = 0;
    uint16_t tmp_texture_id = 0;

    bool geometry_imported = false;
    bool texture_imported = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if('\0' == asset_root_path_[0]) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_solid_color(%s) - Provided asset root path is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_fs_path = fs_path_create(&fs_path, asset_root_path_, config_->geometry_subdirectory, config_->geometry_resource_name, config_->geometry_extension);
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_solid_color(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_pipeline = ui_mesh_geometry_pipeline_import_from_file(renderer_frontend_->gpu_buffer_managers->ui_mesh_vbo_manager, renderer_frontend_->gpu_buffer_managers->ui_mesh_ebo_manager, renderer_frontend_->resource_registries->ui_mesh_geometry_registry, config_->geometry_resource_name, fs_path_fullpath_get(fs_path), &tmp_geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_solid_color(%s) - ui_mesh_geometry_pipeline_import_from_file failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    fs_path_destroy(&fs_path);
    geometry_imported = true;

    // texture
    ret_resource_pipeline = texture_pipeline_import_from_solid_color(renderer_frontend_->renderer_backend_context, renderer_frontend_->resource_registries->texture_registry, config_->texture_resource_name, red_, green_, blue_, &tmp_texture_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_solid_color(%s) - texture_pipeline_import_from_solid_color failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    fs_path_destroy(&fs_path);
    texture_imported = true;

    out_mesh_->geometry_id = tmp_geometry_id;
    out_mesh_->texture_id = tmp_texture_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != fs_path) {
        fs_path_destroy(&fs_path);
    }
    if(geometry_imported) {
        ret_resource_pipeline = ui_mesh_geometry_pipeline_release(renderer_frontend_->gpu_buffer_managers->ui_mesh_vbo_manager, renderer_frontend_->gpu_buffer_managers->ui_mesh_ebo_manager, renderer_frontend_->resource_registries->ui_mesh_geometry_registry, tmp_geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_solid_color(%s) - ui_mesh_geometry_pipeline_release failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(texture_imported) {
        ret_resource_pipeline = texture_pipeline_release(renderer_frontend_->resource_registries->texture_registry, tmp_texture_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_ui_mesh_import_from_solid_color(%s) - texture_pipeline_release failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_mesh_release(renderer_frontend_t* renderer_frontend_, const ui_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = ui_mesh_geometry_pipeline_release(renderer_frontend_->gpu_buffer_managers->ui_mesh_vbo_manager, renderer_frontend_->gpu_buffer_managers->ui_mesh_ebo_manager, renderer_frontend_->resource_registries->ui_mesh_geometry_registry, mesh_->geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_release(%s) - ui_mesh_geometry_pipeline_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = texture_pipeline_release(renderer_frontend_->resource_registries->texture_registry, mesh_->texture_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED; // GeometryのReleaseに成功したのにTextureのReleaseに失敗するのはDATA_CORRUPTED
        ERROR_MESSAGE("renderer_frontend_ui_mesh_release(%s) - texture_pipeline_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_dynamic_ui_text_mesh_draw(renderer_frontend_t* renderer_frontend_, const dynamic_ui_text_mesh_t* mesh_, const mat4x4f_t* model_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    const texture_resource_t* texture_resource = NULL;
    draw_range_t index_range = { 0 };
    size_t byte_offset = 0;
    size_t byte_size = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if(0 != mesh_->range.count % 4 || 0 == mesh_->range.count) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - Provided mesh_->range.count is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(mesh_->range.first, sizeof(ui_text_vertex_t), &byte_offset)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - range overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(mesh_->range.count, sizeof(ui_text_vertex_t), &byte_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - range overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!linear_gpu_buffer_manager_is_in_range(renderer_frontend_->gpu_buffer_managers->ui_text_mesh_dynamic_vbo_manager, byte_offset, byte_size)) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - GPU Buffer Range is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_text_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - ui_text_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_text_mesh_shader_text_color_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader, &mesh_->color);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - ui_text_mesh_shader_text_color_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_text_mesh_shader_model_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader, model_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - ui_text_mesh_shader_model_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_bind(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->dynamic_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - renderer_backend_vao_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    texture_resource = font_registry_texture_resource_get(renderer_frontend_->resource_registries->font_registry, mesh_->font_id);
    if(NULL == texture_resource) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - font_registry_texture_resource_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_texture = texture_resource_bind(texture_resource, TEXTURE_UNIT_DIFFUSE);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = renderer_frontend_result_convert_texture(ret_texture);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - texture_resource_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    index_range.first = 0;
    if(!size_mul_checked(mesh_->range.count / 4, 6, &index_range.count)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - Index count overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_renderer_backend = renderer_backend_draw_elements(renderer_frontend_->renderer_backend_context, RENDERING_PRIMITIVE_TRIANGLES, INDEX_TYPE_U16, &mesh_->range, &index_range);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_draw(%s) - renderer_backend_draw_elements failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_ui_text_mesh_draw(renderer_frontend_t* renderer_frontend_, const static_ui_text_mesh_t* mesh_, const mat4x4f_t* model_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    const texture_resource_t* texture_resource = NULL;
    draw_range_t index_range = { 0 };
    size_t byte_offset = 0;
    size_t byte_size = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if(0 != mesh_->range.draw_range.count % 4 || 0 == mesh_->range.draw_range.count) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - Provided mesh_->range.draw_range.count is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(mesh_->range.draw_range.first, sizeof(ui_text_vertex_t), &byte_offset)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - range overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(mesh_->range.draw_range.count, sizeof(ui_text_vertex_t), &byte_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - range overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!gpu_buffer_manager_is_in_range(renderer_frontend_->gpu_buffer_managers->ui_text_mesh_static_vbo_manager, byte_offset, byte_size)) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - GPU Buffer Range is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_text_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - ui_text_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_text_mesh_shader_text_color_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader, &mesh_->color);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - ui_text_mesh_shader_text_color_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_text_mesh_shader_model_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader, model_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - ui_text_mesh_shader_model_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_bind(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->static_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - renderer_backend_vao_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    texture_resource = font_registry_texture_resource_get(renderer_frontend_->resource_registries->font_registry, mesh_->font_id);
    if(NULL == texture_resource) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - font_registry_texture_resource_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_texture = texture_resource_bind(texture_resource, TEXTURE_UNIT_DIFFUSE);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = renderer_frontend_result_convert_texture(ret_texture);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - texture_resource_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    index_range.first = 0;
    if(!size_mul_checked(mesh_->range.draw_range.count / 4, 6, &index_range.count)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - Index count overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_renderer_backend = renderer_backend_draw_elements(renderer_frontend_->renderer_backend_context, RENDERING_PRIMITIVE_TRIANGLES, INDEX_TYPE_U16, &mesh_->range.draw_range, &index_range);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_draw(%s) - renderer_backend_draw_elements failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_text_mesh_render_update(renderer_frontend_t* renderer_frontend_, const mat4x4f_t* view_matrix_, const mat4x4f_t* projection_matrix_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(view_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(projection_matrix_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_shader = ui_text_mesh_shader_use(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_text_mesh_render_update(%s) - ui_text_mesh_shader_use failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_text_mesh_shader_projection_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader, projection_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_text_mesh_render_update(%s) - ui_text_mesh_shader_projection_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_shader = ui_text_mesh_shader_view_matrix_set(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource->shader, view_matrix_, true);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("renderer_frontend_ui_text_mesh_render_update(%s) - ui_text_mesh_shader_view_matrix_set failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_dynamic_ui_text_mesh_vbo_reset(renderer_frontend_t* renderer_frontend_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_buffer_manager = linear_gpu_buffer_manager_reset(renderer_frontend_->gpu_buffer_managers->ui_text_mesh_dynamic_vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_vbo_reset(%s) - linear_gpu_buffer_manager_reset failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_font_import(renderer_frontend_t* renderer_frontend_, const char* font_name_, int32_t cell_width_, int32_t cell_height_, uint16_t* out_font_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    const font_atlas_asset_t* font_asset = NULL;
    uint16_t tmp_font_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(font_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_font_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    font_asset = font_asset_catalog_find(font_name_, cell_width_, cell_height_);
    if(NULL == font_asset) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_font_import(%s) - Font asset not found.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = font_pipeline_import(renderer_frontend_->renderer_backend_context, renderer_frontend_->resource_registries->font_registry, font_asset, &tmp_font_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_font_import(%s) - font_pipeline_import failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_font_id_ = tmp_font_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_font_release(renderer_frontend_t* renderer_frontend_, uint16_t font_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = font_pipeline_release(renderer_frontend_->resource_registries->font_registry, font_id_);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_font_release(%s) - font_pipeline_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

// TODO: ui_text_mesh_geometry pipelineの新設を検討する
renderer_frontend_result_t renderer_frontend_dynamic_ui_text_mesh_import(renderer_frontend_t* renderer_frontend_, uint16_t font_id_, size_t text_count_, const char* const* texts_, const vec2f_t* positions_, vec4u8_t color_, dynamic_ui_text_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    const font_atlas_asset_t* font_asset = NULL;
    ui_text_mesh_geometry_t* tmp_geometry = NULL;
    dynamic_ui_text_mesh_t tmp_mesh = { 0 };
    const ui_text_vertex_t* tmp_vertices = NULL;
    size_t tmp_vertex_count = 0;
    size_t offset = 0;
    size_t write_size = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(texts_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(positions_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    font_asset = font_registry_atlas_asset_get(renderer_frontend_->resource_registries->font_registry, font_id_);
    if(NULL == font_asset) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_import(%s) - Provided font_id_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_geometry = ui_text_mesh_geometry_create(text_count_, texts_, positions_, font_asset, &tmp_geometry);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_import(%s) - ui_text_mesh_geometry_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_geometry = ui_text_mesh_geometry_vertices_get(tmp_geometry, &tmp_vertices, &tmp_vertex_count);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_import(%s) - ui_text_mesh_geometry_vertices_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    if(!size_mul_checked(sizeof(ui_text_vertex_t), tmp_vertex_count, &write_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_import(%s) - VBO write size overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_buffer_manager = linear_gpu_buffer_manager_write(renderer_frontend_->gpu_buffer_managers->ui_text_mesh_dynamic_vbo_manager, write_size, (const void*)tmp_vertices, &offset);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("renderer_frontend_dynamic_ui_text_mesh_import(%s) - linear_gpu_buffer_manager_write failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ui_text_mesh_geometry_destroy(&tmp_geometry);

    tmp_mesh.color = color_;
    tmp_mesh.font_id = font_id_;
    // Renderer FrontendによってGPU Buffer Managerのbase_alignはsizeof(ui_text_vertex_t)に設定されている。
    // linear_gpu_buffer_manager_write()の成功契約によりallocation offsetはsizeof(ui_text_vertex_t)の整数倍であることが保証されるため、
    // ここではalignmentの再検査を行わない。
    tmp_mesh.range.first = offset / sizeof(ui_text_vertex_t);
    tmp_mesh.range.count = tmp_vertex_count;

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_geometry) {
        ui_text_mesh_geometry_destroy(&tmp_geometry);
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_ui_text_mesh_import(renderer_frontend_t* renderer_frontend_, uint16_t font_id_, size_t text_count_, const char* const* texts_, const vec2f_t* positions_, vec4u8_t color_, static_ui_text_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    const font_atlas_asset_t* font_asset = NULL;
    ui_text_mesh_geometry_t* tmp_geometry = NULL;
    static_ui_text_mesh_t tmp_mesh = { 0 };
    const ui_text_vertex_t* tmp_vertices = NULL;
    size_t tmp_vertex_count = 0;
    size_t write_size = 0;
    range_allocation_t tmp_gpu_allocation = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(texts_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(positions_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    font_asset = font_registry_atlas_asset_get(renderer_frontend_->resource_registries->font_registry, font_id_);
    if(NULL == font_asset) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_import(%s) - Provided font_id_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_geometry = ui_text_mesh_geometry_create(text_count_, texts_, positions_, font_asset, &tmp_geometry);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_import(%s) - ui_text_mesh_geometry_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_geometry = ui_text_mesh_geometry_vertices_get(tmp_geometry, &tmp_vertices, &tmp_vertex_count);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_import(%s) - ui_text_mesh_geometry_vertices_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    if(!size_mul_checked(sizeof(ui_text_vertex_t), tmp_vertex_count, &write_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_import(%s) - VBO write size overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_buffer_manager = gpu_buffer_manager_write(renderer_frontend_->gpu_buffer_managers->ui_text_mesh_static_vbo_manager, write_size, (const void*)tmp_vertices, &tmp_gpu_allocation);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_import(%s) - gpu_buffer_manager_write failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ui_text_mesh_geometry_destroy(&tmp_geometry);

    tmp_mesh.color = color_;
    tmp_mesh.font_id = font_id_;

    tmp_mesh.range.draw_range.first = tmp_gpu_allocation.offset / sizeof(ui_text_vertex_t);
    tmp_mesh.range.draw_range.count = tmp_vertex_count;
    tmp_mesh.range.allocation_info = tmp_gpu_allocation;

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_geometry) {
        ui_text_mesh_geometry_destroy(&tmp_geometry);
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_ui_text_mesh_release(renderer_frontend_t* renderer_frontend_, const static_ui_text_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_free(renderer_frontend_->gpu_buffer_managers->ui_text_mesh_static_vbo_manager, &mesh_->range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("renderer_frontend_static_ui_text_mesh_release(%s) - gpu_buffer_manager_free failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

bool renderer_frontend_is_valid(const renderer_frontend_t* renderer_frontend_) {
    if(NULL == renderer_frontend_) {
        return false;
    }

    if(NULL == renderer_frontend_->renderer_backend_context ||
       NULL == renderer_frontend_->line_mesh_render_resource ||
       NULL == renderer_frontend_->point_mesh_render_resource ||
       NULL == renderer_frontend_->ui_mesh_render_resource ||
       NULL == renderer_frontend_->untextured_mesh_render_resource ||
       NULL == renderer_frontend_->resource_registries ||
       NULL == renderer_frontend_->gpu_buffer_managers) {
        return false;
    }

    // Owned Backend ContextのCanonical Validity
    if(!renderer_backend_is_valid(renderer_frontend_->renderer_backend_context)) {
        return false;
    }

    // Resource Managers.
    if(!line_geometry_resource_manager_is_valid(renderer_frontend_->line_geometry_resource_manager)) {
        return false;
    }
    if(!point_normal_geometry_resource_manager_is_valid(renderer_frontend_->point_normal_geometry_resource_manager)) {
        return false;
    }
    if(!phong_material_registry_is_valid(renderer_frontend_->phong_material_registry)) {
        return false;
    }

    if(!gpu_buffer_managers_is_valid(renderer_frontend_->gpu_buffer_managers)) {
        return false;
    }

    if(!resource_registries_is_valid(renderer_frontend_->resource_registries)) {
        return false;
    }

    if(!line_mesh_render_resource_is_valid(renderer_frontend_->renderer_backend_context, renderer_frontend_->line_mesh_render_resource)) {
        return false;
    }
    if(!point_mesh_render_resource_is_valid(renderer_frontend_->renderer_backend_context, renderer_frontend_->point_mesh_render_resource)) {
        return false;
    }
    if(!ui_mesh_render_resource_is_valid(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_mesh_render_resource)) {
        return false;
    }
    if(!untextured_mesh_render_resource_is_valid(renderer_frontend_->renderer_backend_context, renderer_frontend_->untextured_mesh_render_resource)) {
        return false;
    }
    if(!ui_text_mesh_render_resource_is_valid(renderer_frontend_->renderer_backend_context, renderer_frontend_->ui_text_mesh_render_resource)) {
        return false;
    }

    return true;
}

// AI(ChatGPT) Generated.
void renderer_frontend_gpu_buffer_status_print(renderer_frontend_t* renderer_frontend_) {
    const gpu_buffer_statuses_t* statuses = NULL;

    if(NULL == renderer_frontend_) {
        return;
    }

    gpu_buffer_statuses_update(renderer_frontend_);

    statuses = &renderer_frontend_->gpu_buffer_statuses;

    flockfile(stdout);

    fprintf(stdout, "\033[1;35m[GPU BUFFER STATUS]\n\n");

    gpu_buffer_status_print("Line Geometry VBO", "Lines", &statuses->line_geometry_vbo);
    gpu_buffer_status_print("Point Mesh Static VBO", "Points", &statuses->point_mesh_static_vbo);
    linear_gpu_buffer_status_print("Point Mesh Dynamic VBO", "Points", &statuses->point_mesh_dynamic_vbo);
    gpu_buffer_status_print("UI Mesh VBO", "Geometries", &statuses->ui_mesh_vbo);
    gpu_buffer_status_print("UI Mesh EBO", "Geometries", &statuses->ui_mesh_ebo);
    gpu_buffer_status_print("Untextured Mesh VBO", "Vertices", &statuses->untextured_mesh_vbo);
    gpu_buffer_status_print("UI Text Mesh Static VBO", "Glyphs", &statuses->ui_text_mesh_static_vbo);
    linear_gpu_buffer_status_print("UI Text Mesh Dynamic VBO", "Glyphs", &statuses->ui_text_mesh_dynamic_vbo);
    linear_gpu_buffer_status_print("UI Text Mesh Shared EBO", "Glyphs", &statuses->ui_text_mesh_ebo);

    fprintf(stdout, "\033[0m");

    funlockfile(stdout);
}

static renderer_frontend_result_t resource_managers_create(renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, const renderer_frontend_config_t* config_, line_geometry_resource_manager_t** out_line_geometry_resource_manager_, point_normal_geometry_resource_manager_t** out_point_normal_geometry_resource_manager_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    line_geometry_resource_manager_t* tmp_line_geometry_resource_manager = NULL;
    point_normal_geometry_resource_manager_t* tmp_point_normal_geometry_resource_manager = NULL;

    line_geometry_resource_manager_config_t line_geometry_resource_manager_config = { 0 };
    point_normal_geometry_resource_manager_config_t point_normal_geometry_resource_manager_config = { 0 };

    bool line_geometry_resource_manager_created = false;
    bool point_normal_geometry_resource_manager_created = false;

    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_line_geometry_resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_line_geometry_resource_manager_, ret, RENDERER_FRONTEND_BAD_OPERATION);
    IF_ARG_NULL_GOTO_CLEANUP(out_point_normal_geometry_resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_point_normal_geometry_resource_manager_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    // Line Geometry.
    line_geometry_resource_manager_config.max_geometry_count = config_->registry_config.max_line_geometry_count;
    line_geometry_resource_manager_config.line_capacity = config_->gpu_buffer_config.line_capacity;
    line_geometry_resource_manager_config.max_allocation_count = config_->gpu_buffer_config.line_max_allocation_count;
    ret_resource_pipeline = line_geometry_resource_manager_create(&line_geometry_resource_manager_config, backend_context_, allocator_, &tmp_line_geometry_resource_manager);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("resource_managers_create(%s) - line_geometry_resource_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    line_geometry_resource_manager_created = true;

    // Point Normal Geometry.
    point_normal_geometry_resource_manager_config.max_geometry_count = config_->registry_config.max_point_normal_geometry_count;
    point_normal_geometry_resource_manager_config.triangle_capacity = config_->gpu_buffer_config.point_normal_triangle_capacity;
    point_normal_geometry_resource_manager_config.max_allocation_count = config_->gpu_buffer_config.line_max_allocation_count;
    ret_resource_pipeline = point_normal_geometry_resource_manager_create(&point_normal_geometry_resource_manager_config, backend_context_, allocator_, &tmp_point_normal_geometry_resource_manager);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("resource_managers_create(%s) - point_normal_geometry_resource_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    point_normal_geometry_resource_manager_created = true;

    *out_line_geometry_resource_manager_ = tmp_line_geometry_resource_manager;
    *out_point_normal_geometry_resource_manager_ = tmp_point_normal_geometry_resource_manager;
    tmp_line_geometry_resource_manager = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(point_normal_geometry_resource_manager_created && NULL != tmp_point_normal_geometry_resource_manager) {
        ret_resource_pipeline = point_normal_geometry_resource_manager_deinitialize(tmp_point_normal_geometry_resource_manager);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("resource_managers_create(%s) - point_normal_geometry_resource_manager_deinitialize failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(line_geometry_resource_manager_created && NULL != tmp_line_geometry_resource_manager) {
        ret_resource_pipeline = line_geometry_resource_manager_deinitialize(tmp_line_geometry_resource_manager);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("resource_managers_create(%s) - line_geometry_resource_manager_deinitialize failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

static renderer_frontend_result_t resource_managers_deinitialize(renderer_frontend_t* renderer_frontend_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = line_geometry_resource_manager_deinitialize(renderer_frontend_->line_geometry_resource_manager);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("resource_managers_deinitialize(%s) - line_geometry_resource_manager_deinitialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = point_normal_geometry_resource_manager_deinitialize(renderer_frontend_->point_normal_geometry_resource_manager);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("resource_managers_deinitialize(%s) - point_normal_geometry_resource_manager_deinitialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

// 各registry_create失敗時のrollbackは上位のrenderer_frontend_createに委譲する
static renderer_frontend_result_t resource_registries_create(subsystem_allocator_t* allocator_, const renderer_registry_config_t* config_, resource_registries_t** out_registries_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    resource_registries_t* tmp_registries = NULL;

    point_mesh_geometry_registry_t* tmp_point_mesh_geometry_registry = NULL;
    ui_mesh_geometry_registry_t* tmp_ui_mesh_geometry_registry = NULL;

    texture_registry_t* tmp_texture_registry = NULL;
    font_registry_t* tmp_font_registry = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_registries_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_registries_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(resource_registries_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_registries);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("resource_registries_create(%s) - Failed to allocate resource_registries_t instance.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = point_mesh_geometry_registry_create(config_->max_point_mesh_geometry_count, allocator_, &tmp_point_mesh_geometry_registry);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("resource_registries_create(%s) - point_mesh_geometry_registry_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = ui_mesh_geometry_registry_create(config_->max_ui_mesh_geometry_count, allocator_, &tmp_ui_mesh_geometry_registry);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("resource_registries_create(%s) - ui_mesh_geometry_registry_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = texture_registry_create(config_->max_texture_count, allocator_, &tmp_texture_registry);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("resource_registries_create(%s) - texture_registry_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = font_registry_create(config_->max_font_count, allocator_, &tmp_font_registry);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("resource_registries_create(%s) - font_registry_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    tmp_registries->point_mesh_geometry_registry = tmp_point_mesh_geometry_registry;
    tmp_registries->ui_mesh_geometry_registry = tmp_ui_mesh_geometry_registry;
    tmp_registries->texture_registry = tmp_texture_registry;
    tmp_registries->font_registry = tmp_font_registry;

    *out_registries_ = tmp_registries;
    tmp_registries = NULL;
    tmp_point_mesh_geometry_registry = NULL;
    tmp_ui_mesh_geometry_registry = NULL;
    tmp_texture_registry = NULL;
    tmp_font_registry = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

static void resource_registries_deinitialize(renderer_frontend_t* renderer_frontend_) {
    if(NULL == renderer_frontend_ || NULL == renderer_frontend_->resource_registries || NULL == renderer_frontend_->gpu_buffer_managers) {
        return;
    }

    point_mesh_geometry_registry_deinitialize(
        renderer_frontend_->resource_registries->point_mesh_geometry_registry,
        renderer_frontend_->gpu_buffer_managers->point_mesh_static_vbo_manager);

    ui_mesh_geometry_registry_deinitialize(
        renderer_frontend_->resource_registries->ui_mesh_geometry_registry,
        renderer_frontend_->gpu_buffer_managers->ui_mesh_vbo_manager,
        renderer_frontend_->gpu_buffer_managers->ui_mesh_ebo_manager);

    texture_registry_deinitialize(renderer_frontend_->resource_registries->texture_registry);
    font_registry_deinitialize(renderer_frontend_->resource_registries->font_registry);
}

static renderer_frontend_result_t gpu_buffer_managers_create(subsystem_allocator_t* allocator_, const renderer_gpu_buffer_config_t *config_, renderer_backend_context_t* backend_context_, gpu_buffer_managers_t** out_buffer_managers_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;
    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;

    gpu_buffer_managers_t* tmp_buffer_managers = NULL;

    gpu_buffer_manager_config_t gpu_buffer_manager_config = { 0 };
    linear_gpu_buffer_manager_config_t linear_gpu_buffer_manager_config = { 0 };
    size_t buffer_size = 0;

    size_t ui_text_max_vertex_count = 0;
    size_t ui_text_max_index_count = 0;
    size_t max_glyph_count = 0;
    size_t base_index = 0;
    uint16_t indices[6] = { 0 };
    size_t tmp_offset = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_buffer_managers_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_buffer_managers_, ret, RENDERER_FRONTEND_BAD_OPERATION);
    // TODO: 要検討: capacityは0を許容しても良いかもしれない
    if(0 == config_->dynamic_glyph_capacity || 0 == config_->static_glyph_capacity) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - ui text mesh configuration is not valid(glyph_capacity).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(16384 < config_->dynamic_glyph_capacity || 16384 < config_->static_glyph_capacity) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - ui text mesh configuration is not valid(glyph_capacity).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(0 == config_->static_glyph_max_allocation_count) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - ui text mesh configuration is not valid(static_glyph_max_allocation_count).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(gpu_buffer_managers_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_buffer_managers);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - Failed to allocate gpu_buffer_managers_t instance.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Point Mesh Static VBO Manager
    if(!size_mul_checked(config_->static_point_capacity, sizeof(point_vertex_t), &buffer_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - Point Mesh static vbo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    gpu_buffer_manager_config.base_align = sizeof(point_vertex_t);
    gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    gpu_buffer_manager_config.max_allocation_count = config_->static_point_max_allocation_count;
    gpu_buffer_manager_config.gpu_buffer_size = buffer_size;
    ret_buffer_manager = gpu_buffer_manager_create(backend_context_, &gpu_buffer_manager_config, &tmp_buffer_managers->point_mesh_static_vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - gpu_buffer_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Point Mesh Dynamic VBO Manager
    if(!size_mul_checked(config_->dynamic_point_capacity, sizeof(point_vertex_t), &buffer_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - Point Mesh dynamic vbo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    linear_gpu_buffer_manager_config.base_align = sizeof(point_vertex_t);
    linear_gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_DYNAMIC;
    linear_gpu_buffer_manager_config.gpu_buffer_size = buffer_size;
    ret_buffer_manager = linear_gpu_buffer_manager_create(backend_context_, &linear_gpu_buffer_manager_config, &tmp_buffer_managers->point_mesh_dynamic_vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - linear_gpu_buffer_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // UI Mesh VBO Manager
    if(!size_mul_checked(config_->ui_capacity, sizeof(ui_vertex_t) * 4, &buffer_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - UI Mesh vbo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    gpu_buffer_manager_config.base_align = sizeof(ui_vertex_t);
    gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    gpu_buffer_manager_config.max_allocation_count = config_->ui_max_allocation_count;
    gpu_buffer_manager_config.gpu_buffer_size = buffer_size;
    ret_buffer_manager = gpu_buffer_manager_create(backend_context_, &gpu_buffer_manager_config, &tmp_buffer_managers->ui_mesh_vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - gpu_buffer_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // UI Mesh EBO Manager
    if(!size_mul_checked(config_->ui_capacity, sizeof(uint16_t) * 6, &buffer_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - UI Mesh ebo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    gpu_buffer_manager_config.base_align = sizeof(uint16_t);
    gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    gpu_buffer_manager_config.max_allocation_count = config_->ui_max_allocation_count;
    gpu_buffer_manager_config.gpu_buffer_size = buffer_size;
    ret_buffer_manager = gpu_buffer_manager_create(backend_context_, &gpu_buffer_manager_config, &tmp_buffer_managers->ui_mesh_ebo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - gpu_buffer_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // UI Text Mesh Static VBO Manager
    if(!size_mul_checked(config_->static_glyph_capacity, 4, &ui_text_max_vertex_count)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - UI Text Mesh static text vbo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(ui_text_max_vertex_count, sizeof(ui_text_vertex_t), &buffer_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - UI Text Mesh static text vbo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    gpu_buffer_manager_config.base_align = sizeof(ui_text_vertex_t);
    gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    gpu_buffer_manager_config.gpu_buffer_size = buffer_size;
    gpu_buffer_manager_config.max_allocation_count = config_->static_glyph_max_allocation_count;
    ret_buffer_manager = gpu_buffer_manager_create(backend_context_, &gpu_buffer_manager_config, &tmp_buffer_managers->ui_text_mesh_static_vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - gpu_buffer_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // UI Text Mesh Dynamic VBO Manager
    if(!size_mul_checked(config_->dynamic_glyph_capacity, 4, &ui_text_max_vertex_count)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - UI Text Mesh dynamic text vbo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(ui_text_max_vertex_count, sizeof(ui_text_vertex_t), &buffer_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - UI Text Mesh dynamic text vbo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    linear_gpu_buffer_manager_config.base_align = sizeof(ui_text_vertex_t);
    linear_gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_DYNAMIC;
    linear_gpu_buffer_manager_config.gpu_buffer_size = buffer_size;
    ret_buffer_manager = linear_gpu_buffer_manager_create(backend_context_, &linear_gpu_buffer_manager_config, &tmp_buffer_managers->ui_text_mesh_dynamic_vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - linear_gpu_buffer_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // UI Text Mesh Shared EBO Manager
    max_glyph_count = config_->dynamic_glyph_capacity > config_->static_glyph_capacity ? config_->dynamic_glyph_capacity : config_->static_glyph_capacity;
    if(!size_mul_checked(max_glyph_count, 6, &ui_text_max_index_count)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - UI Text Mesh shared text ebo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(ui_text_max_index_count, sizeof(uint16_t), &buffer_size)) {
        ret = RENDERER_FRONTEND_OVERFLOW;
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - UI Text Mesh shared text ebo overflow.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    linear_gpu_buffer_manager_config.base_align = sizeof(uint16_t);
    linear_gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    linear_gpu_buffer_manager_config.gpu_buffer_size = buffer_size;
    ret_buffer_manager = linear_gpu_buffer_manager_create(backend_context_, &linear_gpu_buffer_manager_config, &tmp_buffer_managers->ui_text_mesh_ebo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("gpu_buffer_managers_create(%s) - linear_gpu_buffer_manager_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    for(size_t i = 0; i != max_glyph_count; ++i) {
        indices[0] = (uint16_t)base_index;
        indices[1] = (uint16_t)(base_index + 1);
        indices[2] = (uint16_t)(base_index + 2);
        indices[3] = (uint16_t)(base_index);
        indices[4] = (uint16_t)(base_index + 2);
        indices[5] = (uint16_t)(base_index + 3);

        ret_buffer_manager = linear_gpu_buffer_manager_write(tmp_buffer_managers->ui_text_mesh_ebo_manager, sizeof(uint16_t) * 6, indices, &tmp_offset);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("gpu_buffer_managers_create(%s) - linear_gpu_buffer_manager_write failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        base_index += 4;
    }

    *out_buffer_managers_ = tmp_buffer_managers;
    tmp_buffer_managers = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }

    if(NULL != tmp_buffer_managers) {
        gpu_buffer_managers_deinitialize(tmp_buffer_managers);
    }
    return ret;
}

static void gpu_buffer_managers_deinitialize(gpu_buffer_managers_t* buffer_managers_) {
    if(NULL == buffer_managers_) {
        return;
    }
    linear_gpu_buffer_manager_destroy(&buffer_managers_->ui_text_mesh_ebo_manager);
    linear_gpu_buffer_manager_destroy(&buffer_managers_->ui_text_mesh_dynamic_vbo_manager);
    gpu_buffer_manager_destroy(&buffer_managers_->ui_text_mesh_static_vbo_manager);
    gpu_buffer_manager_destroy(&buffer_managers_->ui_mesh_ebo_manager);
    gpu_buffer_manager_destroy(&buffer_managers_->ui_mesh_vbo_manager);
    linear_gpu_buffer_manager_destroy(&buffer_managers_->point_mesh_dynamic_vbo_manager);
    gpu_buffer_manager_destroy(&buffer_managers_->point_mesh_static_vbo_manager);
}

// NOTE: 引数のvalidityは呼び出し側で保証する
static renderer_frontend_result_t line_mesh_render_resource_create(subsystem_allocator_t* allocator_, line_geometry_resource_manager_t* resource_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, line_mesh_render_resource_t** out_render_resource_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    line_mesh_render_resource_t* tmp_render_resource = NULL;
    line_mesh_shader_t* tmp_shader = NULL;
    fs_path_t* vertex_shader_path = NULL;
    fs_path_t* fragment_shader_path = NULL;
    renderer_backend_vao_t* tmp_vao = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(executable_directory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(shader_dir_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_render_resource_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_render_resource_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(line_mesh_render_resource_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_render_resource);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("line_mesh_render_resource_create(%s) - Failed to allocate line_mesh_render_resource_t instance.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Line Mesh Shader.
    ret_fs_path = fs_path_create(&vertex_shader_path, executable_directory_, shader_dir_, "line_mesh_shader", "vert");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("line_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_fs_path = fs_path_create(&fragment_shader_path, executable_directory_, shader_dir_, "line_mesh_shader", "frag");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("line_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_shader = line_mesh_shader_create(fs_path_fullpath_get(vertex_shader_path), fs_path_fullpath_get(fragment_shader_path), backend_context_, &tmp_shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("line_mesh_render_resource_create(%s) - Failed to create line mesh shader.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);

    // VAO.
    ret_renderer_backend = renderer_backend_vao_create(backend_context_, &tmp_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("line_mesh_render_resource_create(%s) - renderer_backend_vao_create failed", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Vertex Attribute.
    ret = line_mesh_shader_attribute_initialize(backend_context_, tmp_vao, resource_manager_);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("line_mesh_render_resource_create(%s) - line_mesh_shader_attribute_initialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    tmp_render_resource->shader = tmp_shader;
    tmp_render_resource->vao = tmp_vao;
    *out_render_resource_ = tmp_render_resource;
    tmp_render_resource = NULL;
    tmp_shader = NULL;
    tmp_vao = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }

    // VAO Rollback.
    if(NULL != tmp_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &tmp_vao);
    }

    // Shader Rollback.
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);
    if(NULL != tmp_shader && NULL != backend_context_) {
        line_mesh_shader_destroy(backend_context_, &tmp_shader);
    }
    return ret;
}

static void line_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, line_mesh_render_resource_t* render_resource_) {
    if(NULL == render_resource_) {
        return;
    }
    if(NULL == backend_context_) {
        return;
    }

    if(NULL != render_resource_->vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &render_resource_->vao);
    }

    if(NULL != render_resource_->shader) {
        line_mesh_shader_destroy(backend_context_, &render_resource_->shader);
    }
}

static renderer_frontend_result_t line_mesh_shader_attribute_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, line_geometry_resource_manager_t* resource_manager_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_cleanup = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    bool vao_bound = false;
    bool vbo_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vao_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_vao_bind(backend_context_, vao_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("line_mesh_shader_attribute_initialize(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = true;

    ret_resource_pipeline = line_geometry_resource_manager_vbo_bind(resource_manager_);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("line_mesh_shader_attribute_initialize(%s) - line_geometry_resource_manager_vbo_bind failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = true;

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 0, 3, RENDERER_TYPE_FLOAT, false, sizeof(line_vertex_t), offsetof(line_vertex_t, position));  // 頂点座標(layout = 0)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("line_mesh_shader_attribute_initialize(%s) - Failed to set vertex array attribute.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 1, 4, RENDERER_TYPE_UNSIGNED_BYTE, true, sizeof(line_vertex_t), offsetof(line_vertex_t, color));    // 色情報(layout = 1)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("line_mesh_shader_attribute_initialize(%s) - Failed to set vertex array attribute(color).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = line_geometry_resource_manager_vbo_unbind(resource_manager_);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("line_mesh_shader_attribute_initialize(%s) - Failed to unbind vertex buffer.",renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = false;

    ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("line_mesh_shader_attribute_initialize(%s) - Failed to unbind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = false;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(vbo_bound) {
        ret_resource_pipeline = line_geometry_resource_manager_vbo_unbind(resource_manager_);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("line_mesh_shader_attribute_initialize(%s) - Failed to unbind vertex buffer.",renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(vao_bound) {
        ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ret_cleanup = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
            ERROR_MESSAGE("line_mesh_shader_attribute_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    return ret;
}

static renderer_frontend_result_t line_geometry_import_or_acquire(line_geometry_resource_manager_t* resource_manager_, const line_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!line_geometry_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("line_geometry_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_pipeline = line_geometry_resource_manager_resource_exists(resource_manager_, choco_string_c_str(import_config_->resource_name), &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("line_geometry_import_or_acquire(%s) - line_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_pipeline = line_geometry_resource_manager_resource_acquire(resource_manager_, choco_string_c_str(import_config_->resource_name), &tmp_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("line_geometry_import_or_acquire(%s) - line_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_VERTICES == import_config_->source_type) {
            ret_resource_pipeline = line_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), import_config_->source.vertices.vertices, import_config_->source.vertices.vertex_count, import_config_->create_aabb, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("line_geometry_import_or_acquire(%s) - line_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("line_geometry_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

static renderer_frontend_result_t point_mesh_render_resource_create(subsystem_allocator_t* allocator_, gpu_buffer_manager_t* static_vbo_manager_, linear_gpu_buffer_manager_t* dynamic_vbo_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, point_mesh_render_resource_t** out_render_resource_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    point_mesh_render_resource_t* tmp_render_resource = NULL;
    point_mesh_shader_t* tmp_shader = NULL;
    fs_path_t* vertex_shader_path = NULL;
    fs_path_t* fragment_shader_path = NULL;
    renderer_backend_vao_t* tmp_static_vao = NULL;
    renderer_backend_vao_t* tmp_dynamic_vao = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(static_vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(dynamic_vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(executable_directory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(shader_dir_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_render_resource_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_render_resource_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(point_mesh_render_resource_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_render_resource);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("point_mesh_render_resource_create(%s) - Failed to allocate point_mesh_render_resource_t instance.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Point Mesh Shader.
    ret_fs_path = fs_path_create(&vertex_shader_path, executable_directory_, shader_dir_, "point_mesh_shader", "vert");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("point_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_fs_path = fs_path_create(&fragment_shader_path, executable_directory_, shader_dir_, "point_mesh_shader", "frag");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("point_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_shader = point_mesh_shader_create(fs_path_fullpath_get(vertex_shader_path), fs_path_fullpath_get(fragment_shader_path), backend_context_, &tmp_shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("point_mesh_render_resource_create(%s) - Failed to create point mesh shader.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);

    // VAO.
    ret_renderer_backend = renderer_backend_vao_create(backend_context_, &tmp_static_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_render_resource_create(%s) - renderer_backend_vao_create failed", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_create(backend_context_, &tmp_dynamic_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_render_resource_create(%s) - renderer_backend_vao_create failed", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Vertex Attribute.
    ret = point_mesh_static_vao_initialize(backend_context_, tmp_static_vao, static_vbo_manager_);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("point_mesh_render_resource_create(%s) - point_mesh_static_vao_initialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = point_mesh_dynamic_vao_initialize(backend_context_, tmp_dynamic_vao, dynamic_vbo_manager_);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("point_mesh_render_resource_create(%s) - point_mesh_dynamic_vao_initialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    tmp_render_resource->shader = tmp_shader;
    tmp_render_resource->static_vao = tmp_static_vao;
    tmp_render_resource->dynamic_vao = tmp_dynamic_vao;
    *out_render_resource_ = tmp_render_resource;
    tmp_render_resource = NULL;
    tmp_shader = NULL;
    tmp_static_vao = NULL;
    tmp_dynamic_vao = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }

    // VAO Rollback.
    if(NULL != tmp_dynamic_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &tmp_dynamic_vao);
    }
    if(NULL != tmp_static_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &tmp_static_vao);
    }

    // Shader Rollback.
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);
    if(NULL != tmp_shader && NULL != backend_context_) {
        point_mesh_shader_destroy(backend_context_, &tmp_shader);
    }
    return ret;
}

static void point_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, point_mesh_render_resource_t* render_resource_) {
    if(NULL == render_resource_) {
        return;
    }
    if(NULL == backend_context_) {
        return;
    }

    if(NULL != render_resource_->dynamic_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &render_resource_->dynamic_vao);
    }
    if(NULL != render_resource_->static_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &render_resource_->static_vao);
    }

    if(NULL != render_resource_->shader) {
        point_mesh_shader_destroy(backend_context_, &render_resource_->shader);
    }
}

static renderer_frontend_result_t point_mesh_static_vao_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, gpu_buffer_manager_t* vbo_manager_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_cleanup = RENDERER_FRONTEND_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    bool vao_bound = false;
    bool vbo_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vao_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_vao_bind(backend_context_, vao_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_static_vao_initialize(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = true;

    ret_buffer_manager = gpu_buffer_manager_bind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("point_mesh_static_vao_initialize(%s) - Failed to bind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = true;

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 0, 3, RENDERER_TYPE_FLOAT, false, sizeof(point_vertex_t), offsetof(point_vertex_t, position));  // 頂点座標(layout = 0)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_static_vao_initialize(%s) - Failed to set vertex array attribute(position).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 1, 4, RENDERER_TYPE_UNSIGNED_BYTE, true, sizeof(point_vertex_t), offsetof(point_vertex_t, color));    // 色情報(layout = 1)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_static_vao_initialize(%s) - Failed to set vertex array attribute(color).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_buffer_manager = gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("point_mesh_static_vao_initialize(%s) - Failed to unbind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = false;

    ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_static_vao_initialize(%s) - Failed to unbind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = false;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(vbo_bound) {
        ret_buffer_manager = gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret_cleanup = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("point_mesh_static_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    if(vao_bound) {
        ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ret_cleanup = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
            ERROR_MESSAGE("point_mesh_static_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    return ret;
}

static renderer_frontend_result_t point_mesh_dynamic_vao_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, linear_gpu_buffer_manager_t* vbo_manager_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_cleanup = RENDERER_FRONTEND_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    bool vao_bound = false;
    bool vbo_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vao_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_vao_bind(backend_context_, vao_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_dynamic_vao_initialize(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = true;

    ret_buffer_manager = linear_gpu_buffer_manager_bind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("point_mesh_dynamic_vao_initialize(%s) - Failed to bind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = true;

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 0, 3, RENDERER_TYPE_FLOAT, false, sizeof(point_vertex_t), offsetof(point_vertex_t, position));  // 頂点座標(layout = 0)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_dynamic_vao_initialize(%s) - Failed to set vertex array attribute(position).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 1, 4, RENDERER_TYPE_UNSIGNED_BYTE, true, sizeof(point_vertex_t), offsetof(point_vertex_t, color));    // 色情報(layout = 1)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_dynamic_vao_initialize(%s) - Failed to set vertex array attribute(color).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_buffer_manager = linear_gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("point_mesh_dynamic_vao_initialize(%s) - Failed to unbind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = false;

    ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("point_mesh_dynamic_vao_initialize(%s) - Failed to unbind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = false;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(vbo_bound) {
        ret_buffer_manager = linear_gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret_cleanup = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("point_mesh_dynamic_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    if(vao_bound) {
        ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ret_cleanup = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
            ERROR_MESSAGE("point_mesh_dynamic_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    return ret;
}

static renderer_frontend_result_t ui_mesh_render_resource_create(subsystem_allocator_t* allocator_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, ui_mesh_render_resource_t** out_render_resource_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    ui_mesh_render_resource_t* tmp_render_resource = NULL;
    ui_mesh_shader_t* tmp_shader = NULL;
    fs_path_t* vertex_shader_path = NULL;
    fs_path_t* fragment_shader_path = NULL;
    renderer_backend_vao_t* tmp_vao = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(executable_directory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(shader_dir_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_render_resource_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_render_resource_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(ui_mesh_render_resource_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_render_resource);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("ui_mesh_render_resource_create(%s) - subsystem_allocator_allocate failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // UI Mesh Shader.
    ret_fs_path = fs_path_create(&vertex_shader_path, executable_directory_, shader_dir_, "ui_mesh_shader", "vert");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("ui_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_fs_path = fs_path_create(&fragment_shader_path, executable_directory_, shader_dir_, "ui_mesh_shader", "frag");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("ui_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_shader = ui_mesh_shader_create(fs_path_fullpath_get(vertex_shader_path), fs_path_fullpath_get(fragment_shader_path), backend_context_, &tmp_shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("ui_mesh_render_resource_create(%s) - Failed to create ui mesh shader.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);

    // VAO.
    ret_renderer_backend = renderer_backend_vao_create(backend_context_, &tmp_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_mesh_render_resource_create(%s) - renderer_backend_vao_create failed", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Vertex Attribute.
    ret = ui_mesh_shader_attribute_initialize(backend_context_, tmp_vao, vbo_manager_, ebo_manager_);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("ui_mesh_render_resource_create(%s) - ui_mesh_shader_attribute_initialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    tmp_render_resource->shader = tmp_shader;
    tmp_render_resource->vao = tmp_vao;
    *out_render_resource_ = tmp_render_resource;
    tmp_render_resource = NULL;
    tmp_shader = NULL;
    tmp_vao = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }

    // VAO Rollback.
    if(NULL != tmp_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &tmp_vao);
    }

    // Shader Rollback.
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);
    if(NULL != tmp_shader && NULL != backend_context_) {
        ui_mesh_shader_destroy(backend_context_, &tmp_shader);
    }

    return ret;
}

static void ui_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, ui_mesh_render_resource_t* render_resource_) {
    if(NULL == render_resource_) {
        return;
    }
    if(NULL == backend_context_) {
        return;
    }

    if(NULL != render_resource_->vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &render_resource_->vao);
    }

    if(NULL != render_resource_->shader) {
        ui_mesh_shader_destroy(backend_context_, &render_resource_->shader);
    }
}

static renderer_frontend_result_t ui_mesh_shader_attribute_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_cleanup = RENDERER_FRONTEND_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    bool vao_bound = false;
    bool vbo_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vao_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_vao_bind(backend_context_, vao_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_mesh_shader_attribute_initialize(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = true;

    ret_buffer_manager = gpu_buffer_manager_bind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_mesh_shader_attribute_initialize(%s) - Failed to bind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = true;

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 0, 2, RENDERER_TYPE_FLOAT, false, sizeof(ui_vertex_t), offsetof(ui_vertex_t, position));  // 頂点座標(layout = 0)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_mesh_shader_attribute_initialize(%s) - Failed to set vertex array attribute(vertex).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 1, 2, RENDERER_TYPE_FLOAT, false, sizeof(ui_vertex_t), offsetof(ui_vertex_t, tex_coord));    // テクスチャuv座標(layout = 1)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_mesh_shader_attribute_initialize(%s) - Failed to set vertex array attribute(texture).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_buffer_manager = gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_shader_attribute_initialize(%s) - Failed to unbind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = false;

    ret_buffer_manager = gpu_buffer_manager_bind(ebo_manager_, GPU_BUFFER_TARGET_INDEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_mesh_shader_attribute_initialize(%s) - Failed to bind index buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_mesh_shader_attribute_initialize(%s) - Failed to unbind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = false;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(vbo_bound) {
        ret_buffer_manager = gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret_cleanup = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("ui_mesh_shader_attribute_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    if(vao_bound) {
        ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ret_cleanup = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
            ERROR_MESSAGE("ui_mesh_shader_attribute_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    return ret;
}

static renderer_frontend_result_t untextured_mesh_render_resource_create(subsystem_allocator_t* allocator_, point_normal_geometry_resource_manager_t* resource_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, untextured_mesh_render_resource_t** out_render_resource_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    untextured_mesh_render_resource_t* tmp_render_resource = NULL;
    untextured_mesh_shader_t* tmp_shader = NULL;
    fs_path_t* vertex_shader_path = NULL;
    fs_path_t* fragment_shader_path = NULL;
    renderer_backend_vao_t* tmp_vao = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(executable_directory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(shader_dir_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_render_resource_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_render_resource_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(untextured_mesh_render_resource_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_render_resource);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("untextured_mesh_render_resource_create(%s) - subsystem_allocator_allocate failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Untextured Mesh Shader.
    ret_fs_path = fs_path_create(&vertex_shader_path, executable_directory_, shader_dir_, "untextured_mesh_shader", "vert");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("untextured_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_fs_path = fs_path_create(&fragment_shader_path, executable_directory_, shader_dir_, "untextured_mesh_shader", "frag");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("untextured_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_shader = untextured_mesh_shader_create(fs_path_fullpath_get(vertex_shader_path), fs_path_fullpath_get(fragment_shader_path), backend_context_, &tmp_shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("untextured_mesh_render_resource_create(%s) - Failed to create untextured mesh shader.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);

    // VAO.
    ret_renderer_backend = renderer_backend_vao_create(backend_context_, &tmp_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("untextured_mesh_render_resource_create(%s) - renderer_backend_vao_create failed", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Vertex Attribute.
    ret = untextured_mesh_shader_attribute_initialize(backend_context_, tmp_vao, resource_manager_);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_mesh_render_resource_create(%s) - untextured_mesh_shader_attribute_initialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    tmp_render_resource->shader = tmp_shader;
    tmp_render_resource->vao = tmp_vao;
    *out_render_resource_ = tmp_render_resource;
    tmp_render_resource = NULL;
    tmp_shader = NULL;
    tmp_vao = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }

    // VAO Rollback.
    if(NULL != tmp_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &tmp_vao);
    }

    // Shader Rollback.
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);
    if(NULL != tmp_shader && NULL != backend_context_) {
        untextured_mesh_shader_destroy(backend_context_, &tmp_shader);
    }
    return ret;
}

static void untextured_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, untextured_mesh_render_resource_t* render_resource_) {
    if(NULL == render_resource_) {
        return;
    }
    if(NULL == backend_context_) {
        return;
    }

    if(NULL != render_resource_->vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &render_resource_->vao);
    }

    if(NULL != render_resource_->shader) {
        untextured_mesh_shader_destroy(backend_context_, &render_resource_->shader);
    }
}

static renderer_frontend_result_t untextured_mesh_shader_attribute_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, point_normal_geometry_resource_manager_t* resource_manager_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_cleanup = RENDERER_FRONTEND_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    bool vao_bound = false;
    bool vbo_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vao_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_vao_bind(backend_context_, vao_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("untextured_mesh_shader_attribute_initialize(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = true;

    ret_resource_pipeline = point_normal_geometry_resource_manager_vbo_bind(resource_manager_);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("untextured_mesh_shader_attribute_initialize(%s) - Failed to bind vertex buffer.",renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = true;

    // attribute
    // position: vec3f_t 12byte
    // normal: vec4i8_t 4byte(x, y, z, padding)
    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 0, 3, RENDERER_TYPE_FLOAT, false, sizeof(point_normal_vertex_t), offsetof(point_normal_vertex_t, position));  // 座標情報(layout = 0)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("attribute_initialize(%s) - Failed to set vertex array attribute(position).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 1, 3, RENDERER_TYPE_BYTE, true, sizeof(point_normal_vertex_t), offsetof(point_normal_vertex_t, normal));    // 法線情報(layout = 1)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("untextured_mesh_shader_attribute_initialize(%s) - Failed to set vertex array attribute(normal).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = point_normal_geometry_resource_manager_vbo_unbind(resource_manager_);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("untextured_mesh_shader_attribute_initialize(%s) - Failed to unbind vertex buffer.",renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = false;

    ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("untextured_mesh_shader_attribute_initialize(%s) - Failed to unbind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = false;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(vbo_bound) {
        ret_resource_pipeline = point_normal_geometry_resource_manager_vbo_unbind(resource_manager_);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret_cleanup = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("point_normal_geometry_resource_manager_vbo_unbind failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    if(vao_bound) {
        ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ret_cleanup = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
            ERROR_MESSAGE("untextured_mesh_shader_attribute_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    return ret;
}

static renderer_frontend_result_t ui_text_mesh_render_resource_create(subsystem_allocator_t* allocator_, gpu_buffer_manager_t* static_vbo_manager_, linear_gpu_buffer_manager_t* dynamic_vbo_manager_, linear_gpu_buffer_manager_t* ebo_manager_, renderer_backend_context_t* backend_context_, const char* executable_directory_, const char* shader_dir_, ui_text_mesh_render_resource_t** out_render_resource_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    shader_result_t ret_shader = SHADER_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;

    ui_text_mesh_render_resource_t* tmp_render_resource = NULL;

    ui_text_mesh_shader_t* tmp_shader = NULL;
    fs_path_t* vertex_shader_path = NULL;
    fs_path_t* fragment_shader_path = NULL;

    renderer_backend_vao_t* tmp_static_vao = NULL;
    renderer_backend_vao_t* tmp_dynamic_vao = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(static_vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(dynamic_vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(executable_directory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(shader_dir_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_render_resource_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_render_resource_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(ui_text_mesh_render_resource_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_render_resource);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = renderer_frontend_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("ui_text_mesh_render_resource_create(%s) - subsystem_allocator_allocate failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // UI Text Mesh Shader.
    ret_fs_path = fs_path_create(&vertex_shader_path, executable_directory_, shader_dir_, "ui_text_mesh_shader", "vert");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("ui_text_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_fs_path = fs_path_create(&fragment_shader_path, executable_directory_, shader_dir_, "ui_text_mesh_shader", "frag");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("ui_text_mesh_render_resource_create(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_shader = ui_text_mesh_shader_create(fs_path_fullpath_get(vertex_shader_path), fs_path_fullpath_get(fragment_shader_path), backend_context_, &tmp_shader);
    if(SHADER_SUCCESS != ret_shader) {
        ret = renderer_frontend_result_convert_shader(ret_shader);
        ERROR_MESSAGE("ui_text_mesh_render_resource_create(%s) - Failed to create ui text mesh shader.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);

    // VAO(Static Text).
    ret_renderer_backend = renderer_backend_vao_create(backend_context_, &tmp_static_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_render_resource_create(%s) - renderer_backend_vao_create failed", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Vertex Attribute.
    ret = ui_text_mesh_static_vao_initialize(backend_context_, tmp_static_vao, static_vbo_manager_, ebo_manager_);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("ui_text_mesh_render_resource_create(%s) - ui_text_mesh_static_vao_initialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // VAO(Dynamic Text).
    ret_renderer_backend = renderer_backend_vao_create(backend_context_, &tmp_dynamic_vao);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_render_resource_create(%s) - renderer_backend_vao_create failed", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Vertex Attribute.
    ret = ui_text_mesh_dynamic_vao_initialize(backend_context_, tmp_dynamic_vao, dynamic_vbo_manager_, ebo_manager_);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("ui_text_mesh_render_resource_create(%s) - ui_text_mesh_dynamic_vao_initialize failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    tmp_render_resource->shader = tmp_shader;
    tmp_render_resource->dynamic_vao = tmp_dynamic_vao;
    tmp_render_resource->static_vao = tmp_static_vao;

    *out_render_resource_ = tmp_render_resource;
    tmp_render_resource = NULL;
    tmp_shader = NULL;
    tmp_static_vao = NULL;
    tmp_dynamic_vao = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }

    // VAO Rollback.
    if(NULL != tmp_dynamic_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &tmp_dynamic_vao);
    }
    if(NULL != tmp_static_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &tmp_static_vao);
    }

    // Shader Rollback.
    fs_path_destroy(&vertex_shader_path);
    fs_path_destroy(&fragment_shader_path);
    if(NULL != tmp_shader && NULL != backend_context_) {
        ui_text_mesh_shader_destroy(backend_context_, &tmp_shader);
    }
    return ret;
}

static void ui_text_mesh_render_resource_deinitialize(renderer_backend_context_t* backend_context_, ui_text_mesh_render_resource_t* render_resource_) {
    if(NULL == render_resource_) {
        return;
    }
    if(NULL == backend_context_) {
        return;
    }

    if(NULL != render_resource_->static_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &render_resource_->static_vao);
    }
    if(NULL != render_resource_->dynamic_vao && NULL != backend_context_) {
        renderer_backend_vao_destroy(backend_context_, &render_resource_->dynamic_vao);
    }

    if(NULL != render_resource_->shader) {
        ui_text_mesh_shader_destroy(backend_context_, &render_resource_->shader);
    }
}

static renderer_frontend_result_t ui_text_mesh_static_vao_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, gpu_buffer_manager_t* vbo_manager_, linear_gpu_buffer_manager_t* ebo_manager_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_cleanup = RENDERER_FRONTEND_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    bool vao_bound = false;
    bool vbo_bound = false;
    bool ebo_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vao_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_vao_bind(backend_context_, vao_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_static_vao_initialize(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = true;

    ret_buffer_manager = gpu_buffer_manager_bind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_text_mesh_static_vao_initialize(%s) - Failed to bind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = true;

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 0, 2, RENDERER_TYPE_FLOAT, false, sizeof(ui_text_vertex_t), offsetof(ui_text_vertex_t, position));  // 頂点座標(layout = 0)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_static_vao_initialize(%s) - Failed to set vertex array attribute(vertex).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 1, 2, RENDERER_TYPE_UNSIGNED_SHORT, false, sizeof(ui_text_vertex_t), offsetof(ui_text_vertex_t, tex_coord));    // テクスチャuv座標(layout = 1)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_static_vao_initialize(%s) - Failed to set vertex array attribute(texture).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_buffer_manager = gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_text_mesh_static_vao_initialize(%s) - Failed to unbind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = false;

    ret_buffer_manager = linear_gpu_buffer_manager_bind(ebo_manager_, GPU_BUFFER_TARGET_INDEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_text_mesh_static_vao_initialize(%s) - Failed to bind index buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ebo_bound = true;

    ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_static_vao_initialize(%s) - Failed to unbind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = false;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(ebo_bound) {
        ret_buffer_manager = linear_gpu_buffer_manager_unbind(ebo_manager_, GPU_BUFFER_TARGET_INDEX);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret_cleanup = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("ui_text_mesh_static_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    if(vbo_bound) {
        ret_buffer_manager = gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret_cleanup = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("ui_text_mesh_static_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    if(vao_bound) {
        ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ret_cleanup = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
            ERROR_MESSAGE("ui_text_mesh_static_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    return ret;
}

static renderer_frontend_result_t ui_text_mesh_dynamic_vao_initialize(renderer_backend_context_t* backend_context_, const renderer_backend_vao_t* vao_, linear_gpu_buffer_manager_t* vbo_manager_, linear_gpu_buffer_manager_t* ebo_manager_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    renderer_frontend_result_t ret_cleanup = RENDERER_FRONTEND_INVALID_ARGUMENT;
    renderer_backend_result_t ret_renderer_backend = RENDERER_BACKEND_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    bool vao_bound = false;
    bool vbo_bound = false;
    bool ebo_bound = false;

    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vao_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_renderer_backend = renderer_backend_vao_bind(backend_context_, vao_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize(%s) - Failed to bind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = true;

    ret_buffer_manager = linear_gpu_buffer_manager_bind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize(%s) - Failed to bind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = true;

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 0, 2, RENDERER_TYPE_FLOAT, false, sizeof(ui_text_vertex_t), offsetof(ui_text_vertex_t, position));  // 頂点座標(layout = 0)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize(%s) - Failed to set vertex array attribute(vertex).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_renderer_backend = renderer_backend_vao_attribute_set(backend_context_, 1, 2, RENDERER_TYPE_UNSIGNED_SHORT, false, sizeof(ui_text_vertex_t), offsetof(ui_text_vertex_t, tex_coord));    // テクスチャuv座標(layout = 1)
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize(%s) - Failed to set vertex array attribute(texture).", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_buffer_manager = linear_gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize(%s) - Failed to unbind vertex buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vbo_bound = false;

    ret_buffer_manager = linear_gpu_buffer_manager_bind(ebo_manager_, GPU_BUFFER_TARGET_INDEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize(%s) - Failed to bind index buffer.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ebo_bound = true;

    ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
    if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
        ret = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
        ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize(%s) - Failed to unbind vertex array.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    vao_bound = false;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(ebo_bound) {
        ret_buffer_manager = linear_gpu_buffer_manager_unbind(ebo_manager_, GPU_BUFFER_TARGET_INDEX);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret_cleanup = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    if(vbo_bound) {
        ret_buffer_manager = linear_gpu_buffer_manager_unbind(vbo_manager_, GPU_BUFFER_TARGET_VERTEX);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret_cleanup = renderer_frontend_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    if(vao_bound) {
        ret_renderer_backend = renderer_backend_vao_unbind(backend_context_);
        if(RENDERER_BACKEND_SUCCESS != ret_renderer_backend) {
            ret_cleanup = renderer_frontend_result_convert_renderer_backend(ret_renderer_backend);
            ERROR_MESSAGE("ui_text_mesh_dynamic_vao_initialize failed. %s", renderer_frontend_result_to_str(ret_cleanup));
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            return ret;
        }
    }
    return ret;
}

static bool resource_registries_is_valid(const resource_registries_t* registry_) {
    if(NULL == registry_) {
        return false;
    }
    if(!point_mesh_geometry_registry_is_valid(registry_->point_mesh_geometry_registry)) {
        return false;
    }
    if(!ui_mesh_geometry_registry_is_valid(registry_->ui_mesh_geometry_registry)) {
        return false;
    }
    if(!texture_registry_is_valid(registry_->texture_registry)) {
        return false;
    }
    if(!font_registry_is_valid(registry_->font_registry)) {
        return false;
    }
    return true;
}

static bool gpu_buffer_managers_is_valid(const gpu_buffer_managers_t* buffer_managers_) {
    if(NULL == buffer_managers_) {
        return false;
    }
    if(!gpu_buffer_manager_is_valid(buffer_managers_->point_mesh_static_vbo_manager)) {
        return false;
    }
    if(!linear_gpu_buffer_manager_is_valid(buffer_managers_->point_mesh_dynamic_vbo_manager)) {
        return false;
    }
    if(!gpu_buffer_manager_is_valid(buffer_managers_->ui_mesh_vbo_manager)) {
        return false;
    }
    if(!gpu_buffer_manager_is_valid(buffer_managers_->ui_mesh_ebo_manager)) {
        return false;
    }
    if(!gpu_buffer_manager_is_valid(buffer_managers_->ui_text_mesh_static_vbo_manager)) {
        return false;
    }
    if(!linear_gpu_buffer_manager_is_valid(buffer_managers_->ui_text_mesh_dynamic_vbo_manager)) {
        return false;
    }
    if(!linear_gpu_buffer_manager_is_valid(buffer_managers_->ui_text_mesh_ebo_manager)) {
        return false;
    }
    return true;
}

static bool line_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const line_mesh_render_resource_t* render_resource_) {
    if(NULL == backend_context_ || NULL == render_resource_) {
        return false;
    }

    if(NULL == render_resource_->shader ||
       NULL == render_resource_->vao) {
        return false;
    }

    // General Allocator管理のOwned Resource
    if(!general_allocator_ptr_is_allocated(render_resource_->shader)) {
        return false;
    }

    if(!renderer_backend_vao_is_valid(backend_context_, render_resource_->vao)) {
        return false;
    }
    if(!line_mesh_shader_is_valid(backend_context_, render_resource_->shader)) {
        return false;
    }

    return true;
}

static bool point_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const point_mesh_render_resource_t* render_resource_) {
    if(NULL == backend_context_ || NULL == render_resource_) {
        return false;
    }

    if(NULL == render_resource_->shader ||
       NULL == render_resource_->static_vao ||
       NULL == render_resource_->dynamic_vao) {
        return false;
    }

    // General Allocator管理のOwned Resource
    if(!general_allocator_ptr_is_allocated(render_resource_->shader)) {
        return false;
    }

    if(!renderer_backend_vao_is_valid(backend_context_, render_resource_->static_vao)) {
        return false;
    }
    if(!renderer_backend_vao_is_valid(backend_context_, render_resource_->dynamic_vao)) {
        return false;
    }

    if(!point_mesh_shader_is_valid(backend_context_, render_resource_->shader)) {
        return false;
    }

    return true;
}

static bool ui_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const ui_mesh_render_resource_t* render_resource_) {
    if(NULL == backend_context_ || NULL == render_resource_) {
        return false;
    }

    if(NULL == render_resource_->shader ||
       NULL == render_resource_->vao) {
        return false;
    }

    // General Allocator管理のOwned Resource
    if(!general_allocator_ptr_is_allocated(render_resource_->shader)) {
        return false;
    }

    if(!renderer_backend_vao_is_valid(backend_context_, render_resource_->vao)) {
        return false;
    }

    if(!ui_mesh_shader_is_valid(backend_context_, render_resource_->shader)) {
        return false;
    }

    return true;
}

static bool untextured_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const untextured_mesh_render_resource_t* render_resource_) {
    if(NULL == backend_context_ || NULL == render_resource_) {
        return false;
    }

    if(NULL == render_resource_->shader ||
       NULL == render_resource_->vao) {
        return false;
    }

    // General Allocator管理のOwned Resource
    if(!general_allocator_ptr_is_allocated(render_resource_->shader)) {
        return false;
    }

    if(!renderer_backend_vao_is_valid(backend_context_, render_resource_->vao)) {
        return false;
    }
    if(!untextured_mesh_shader_is_valid(backend_context_, render_resource_->shader)) {
        return false;
    }

    return true;
}

static bool ui_text_mesh_render_resource_is_valid(const renderer_backend_context_t* backend_context_, const ui_text_mesh_render_resource_t* render_resource_) {
    if(NULL == backend_context_ || NULL == render_resource_) {
        return false;
    }

    if(NULL == render_resource_->shader ||
       NULL == render_resource_->static_vao ||
       NULL == render_resource_->dynamic_vao) {
        return false;
    }

    // General Allocator管理のOwned Resource
    if(!general_allocator_ptr_is_allocated(render_resource_->shader)) {
        return false;
    }

    if(!renderer_backend_vao_is_valid(backend_context_, render_resource_->static_vao)) {
        return false;
    }
    if(!renderer_backend_vao_is_valid(backend_context_, render_resource_->dynamic_vao)) {
        return false;
    }

    if(!ui_text_mesh_shader_is_valid(backend_context_, render_resource_->shader)) {
        return false;
    }

    return true;
}

// AI(ChatGPT) Generated.
static void gpu_buffer_statuses_update(renderer_frontend_t* renderer_frontend_) {
    const gpu_buffer_managers_t* managers = NULL;
    gpu_buffer_statuses_t* statuses = NULL;

    if(NULL == renderer_frontend_) {
        return;
    }

    if(NULL == renderer_frontend_->gpu_buffer_managers) {
        return;
    }

    managers = renderer_frontend_->gpu_buffer_managers;
    statuses = &renderer_frontend_->gpu_buffer_statuses;

    // Line Geometry VBO
    // gpu_buffer_status_get(managers->line_geometry_vbo_manager, sizeof(line_vertex_t) * 2, &statuses->line_geometry_vbo);

    // Point Mesh Static VBO
    gpu_buffer_status_get(managers->point_mesh_static_vbo_manager, sizeof(point_vertex_t), &statuses->point_mesh_static_vbo);

    // Point Mesh Dynamic VBO
    linear_gpu_buffer_status_get(managers->point_mesh_dynamic_vbo_manager, sizeof(point_vertex_t), &statuses->point_mesh_dynamic_vbo);

    // UI Mesh VBO
    gpu_buffer_status_get(managers->ui_mesh_vbo_manager, sizeof(ui_vertex_t) * 4, &statuses->ui_mesh_vbo);

    // UI Mesh EBO
    gpu_buffer_status_get(managers->ui_mesh_ebo_manager, sizeof(uint16_t) * 6, &statuses->ui_mesh_ebo);

    // Untextured Mesh VBO
    // gpu_buffer_status_get(managers->untextured_mesh_vbo_manager, sizeof(point_normal_vertex_t), &statuses->untextured_mesh_vbo);

    // UI Text Mesh Static VBO
    gpu_buffer_status_get(managers->ui_text_mesh_static_vbo_manager, sizeof(ui_text_vertex_t) * 4, &statuses->ui_text_mesh_static_vbo);

    // UI Text Mesh Dynamic VBO
    linear_gpu_buffer_status_get(managers->ui_text_mesh_dynamic_vbo_manager, sizeof(ui_text_vertex_t) * 4, &statuses->ui_text_mesh_dynamic_vbo);

    // UI Text Mesh Shared EBO
    linear_gpu_buffer_status_get(managers->ui_text_mesh_ebo_manager, sizeof(uint16_t) * 6, &statuses->ui_text_mesh_ebo);
}

// AI(ChatGPT) Generated.
static void gpu_buffer_status_get(const gpu_buffer_manager_t* buffer_manager_, size_t bytes_per_element_, gpu_buffer_status_t* out_status_) {
    gpu_buffer_manager_status_t status = { 0 };

    if(NULL == buffer_manager_ || NULL == out_status_) {
        return;
    }

    if(0 == bytes_per_element_) {
        return;
    }

    gpu_buffer_manager_status_get(buffer_manager_, &status);

    out_status_->gpu_buffer_size = status.gpu_buffer_size;
    out_status_->allocated_size = status.allocated_size;
    out_status_->free_size = status.free_size;
    out_status_->base_align = status.base_align;
    out_status_->buffer_usage = status.buffer_usage;
    out_status_->allocation_count = status.allocation_count;
    out_status_->max_allocation_count = status.max_allocation_count;
    out_status_->free_block_count = status.free_block_count;
    out_status_->largest_free_block_size = status.largest_free_block_size;
    out_status_->max_allocatable_size = status.max_allocatable_size;

    out_status_->element_capacity = status.gpu_buffer_size / bytes_per_element_;
    out_status_->used_element_count = status.allocated_size / bytes_per_element_;
}

// AI(ChatGPT) Generated.
static void linear_gpu_buffer_status_get(const linear_gpu_buffer_manager_t* buffer_manager_, size_t bytes_per_element_, linear_gpu_buffer_status_t* out_status_) {
    linear_gpu_buffer_manager_status_t status = { 0 };

    if(NULL == buffer_manager_ || NULL == out_status_) {
        return;
    }

    if(0 == bytes_per_element_) {
        return;
    }

    linear_gpu_buffer_manager_status_get(buffer_manager_, &status);

    out_status_->gpu_buffer_size = status.gpu_buffer_size;
    out_status_->used_size = status.used_size;
    out_status_->free_size = status.free_size;
    out_status_->base_align = status.base_align;
    out_status_->buffer_usage = status.buffer_usage;

    out_status_->element_capacity = status.gpu_buffer_size / bytes_per_element_;
    out_status_->used_element_count = status.used_size / bytes_per_element_;
}

// AI(ChatGPT) Generated.
// progress barの両端の[]を除いた最大文字数は30文字固定
static void usage_print(const char* name_, const char* unit_, size_t value_, size_t capacity_) {
    char progress_bar[33] = { 0 };
    double usage_percentage = 0.0;

    if(NULL == name_ || NULL == unit_) {
        return;
    }
    if(0 == capacity_ || capacity_ < value_) {
        return;
    }
    if(!progress_bar_generate(value_, capacity_, 30, progress_bar, sizeof(progress_bar))) {
        return;
    }

    usage_percentage = ((double)value_ / (double)capacity_) * 100.0;
    fprintf(stdout, "    %-17s %s %6.2f%%\n", name_, progress_bar, usage_percentage);
    fprintf(stdout, "    %-17s %zu / %zu %s\n", "", value_, capacity_, unit_);
}

// AI(ChatGPT) Generated.
static void gpu_buffer_status_print(const char* name_, const char* element_unit_, const gpu_buffer_status_t* status_) {
    if(NULL == name_ || NULL == element_unit_ || NULL == status_) {
        return;
    }

    fprintf(stdout, "  %s (%s / RANGE)\n", name_, BUFFER_USAGE_STATIC == status_->buffer_usage ? "STATIC" : "DYNAMIC");
    usage_print("Buffer Usage", "Bytes", status_->allocated_size, status_->gpu_buffer_size);

    usage_print("Element Usage", element_unit_, status_->used_element_count, status_->element_capacity);
    usage_print("Allocation Usage", "Allocations", status_->allocation_count, status_->max_allocation_count);

    fprintf(stdout, "\n");
    fprintf(stdout, "    Free Size            = %zu Bytes\n", status_->free_size);
    fprintf(stdout, "    Base Alignment       = %zu Bytes\n", status_->base_align);
    fprintf(stdout, "    Free Block Count     = %zu\n", status_->free_block_count);
    fprintf(stdout, "    Largest Free Block   = %zu Bytes\n", status_->largest_free_block_size);
    fprintf(stdout, "    Max Allocatable Size = %zu Bytes\n", status_->max_allocatable_size);
    fprintf(stdout, "\n");
}

// AI(ChatGPT) Generated.
static void linear_gpu_buffer_status_print(const char* name_, const char* element_unit_, const linear_gpu_buffer_status_t* status_) {
    if(NULL == name_ || NULL == element_unit_ || NULL == status_) {
        return;
    }

    fprintf(stdout, "  %s (%s / LINEAR)\n", name_, BUFFER_USAGE_STATIC == status_->buffer_usage ? "STATIC" : "DYNAMIC");

    usage_print("Buffer Usage", "Bytes", status_->used_size, status_->gpu_buffer_size);
    usage_print("Element Usage", element_unit_, status_->used_element_count, status_->element_capacity);

    fprintf(stdout, "\n");
    fprintf(stdout, "    Free Size            = %zu Bytes\n", status_->free_size);
    fprintf(stdout, "    Base Alignment       = %zu Bytes\n", status_->base_align);
    fprintf(stdout, "\n");
}
