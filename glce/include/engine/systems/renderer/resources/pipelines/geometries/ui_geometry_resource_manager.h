// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup renderer
 *
 * @file ui_geometry_resource_manager.h
 * @author chocolate-pie24
 * @brief UI Geometryの生成、GPU頂点データ転送、
 *        Registry登録および利用権返却を提供する。
 *
 * @details
 * UI Geometry Configuration Fileから矩形の構成情報を読み込み、
 * UI Geometryの生成、GPU Buffer Managerへの頂点データ転送、
 * Geometry Registryへの登録を一連のOperationとして実行する。
 *
 * 本PipelineはResourceの生成・登録手順を調整するものであり、
 * 登録済みResourceやGPU Buffer Manager自体を恒久的に所有しない。
 *
 * @section ui_geometry_resource_manager_boundary_contract Module Boundary Contract
 *
 * @par Resource Ownership
 * - UI Geometry Configuration Fileの読み込みと解析は
 *   UI Geometry Config Loaderへ委譲する。
 * - CPU Geometryの生成はUI Geometry Moduleへ委譲する。
 * - GPU頂点データの転送とVBO Allocationの確保は
 *   GPU Buffer Managerへ委譲する。
 * - Resource Nameの複製と登録状態の管理は
 *   Geometry Registryへ委譲する。
 * - GPU Buffer ManagerとGeometry Registryはcallerが所有し、
 *   本PipelineはOperation中にborrowする。
 * - 新規登録成功時、CPU GeometryとVBO Allocationの
 *   解放責務はGeometry Registryへ移転する。
 * - 登録済みResourceのlifetimeは、
 *   Geometry RegistryのReference Countによって管理される。
 *
 * @par Configuration / Trust Boundary
 * - 入力ファイルはUI Geometry Configuration Formatに従う
 *   `.ui_geom`ファイルとする。
 * - ファイルのsyntax、supported key、required field、
 *   value representationおよびsemantic validityの検証は
 *   UI Geometry Config Loaderが所有する。
 * - Loaderの成功によって、取得したui_geom_config_tは
 *   trusted internal representationとして受理される。
 * - 本PipelineはLoaderによるValidationを重複しない。
 * - 入力ファイルやその内容のownershipは取得しない。
 *
 * @par Geometry Construction
 * - 1つのUI Geometryは1つの矩形領域を表す。
 * - 矩形領域は2枚の三角形、合計6頂点で構成する。
 * - 矩形の幅と高さには、読み込んだicon_widthと
 *   icon_heightを使用する。
 * - 頂点位置とTexture UV座標を構築し、
 *   ui_geometry_create_from_indexed_data()へ渡す。
 * - 生成するCPU Geometryは頂点位置とUV座標を保持する。
 * - Texture Resource自体の生成、登録、Ownership管理は行わない。
 *
 * @par VBO Allocation / Draw Range
 * - UI Meshの各頂点はui_vertex_tによって表現する。
 * - VBOへの書込サイズはvertex_count * sizeof(ui_vertex_t)とする。
 * - VBO Allocation Offsetはsizeof(ui_vertex_t)で割り切れる必要がある。
 * - Draw Rangeの開始頂点は、Allocation Offset / sizeof(ui_vertex_t)として算出する。
 * - callerは、base_alignがsizeof(ui_vertex_t)に設定されたGPU Buffer Managerを提供しなければならない。
 *
 * @par Reference Counting / Release
 * - 本Pipelineは登録済みResourceのReference Countを保持しない。
 * - 新規登録成功時、Reference Countは1となり、
 *   callerは最初の利用権を取得する。
 * - release()はGeometry Registryのrelease()へ処理を委譲する。
 * - Reference Countが2以上の場合、利用権を1つ返却するだけで、
 *   CPU GeometryとVBO Allocationを維持する。
 * - 最後の利用権を返却した場合、Geometry Registryが
 *   CPU GeometryとVBO Allocationを解放する。
 * - 他のcallerによる利用権の取得はGeometry Registryの
 *   acquire()によって行う。
 *
 * @par Failure / Rollback
 * - Loaderによるファイルの読み込み・解析に失敗した場合、
 *   CPU GeometryとVBO Allocationの生成を開始しない。
 * - Registryへの登録前に発生した回復可能な失敗では、
 *   本Operationで確保したCPU GeometryとVBO Allocationを解放する。
 * - VBO Allocationのrollbackに失敗した場合は
 *   DATA_CORRUPTEDとして扱う。
 * - DATA_CORRUPTED発生時は、所有関係や内部状態を
 *   安全に判断できない可能性があるため、
 *   通常のcleanupによる解放を行わない。
 * - Import失敗時はGeometry IDを出力しない。
 * - Registryへの登録後は、Resourceの解放を
 *   Geometry Registryのlifetime管理へ委譲する。
 *
 * @par Lifetime
 * - callerはPipelineのOperation中、
 *   GPU Buffer ManagerとGeometry Registryが利用可能であることを保証する。
 * - Geometry RegistryがVBO Allocationを所有している間、
 *   対応するGPU Buffer Managerは利用可能である必要がある。
 * - GPU Buffer ManagerのBackend Contextに関するlifetimeは、
 *   GPU Buffer Manager自身のModule Boundary Contractに従う。
 *
 * @par AI支援
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_UI_GEOMETRY_RESOURCE_MANAGER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_UI_GEOMETRY_RESOURCE_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct ui_geometry_resource_manager ui_geometry_resource_manager_t;

typedef struct renderer_backend_context renderer_backend_context_t;
typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct ui_vertex ui_vertex_t;
typedef struct draw_range draw_range_t;
typedef struct gpu_buffer_manager_status gpu_buffer_manager_status_t;

typedef struct ui_geometry_resource_manager_config {
    size_t max_geometry_count;      /**< 最大登録Geometry数 */
    size_t ui_capacity;
    size_t max_allocation_count;    /**< 最大同時GPU Allocation数 */
} ui_geometry_resource_manager_config_t;

// resource_pipeline_result_t ui_geometry_resource_manager_import_from_file(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, ui_geometry_registry_t* geometry_registry_, const char* resource_name_, const char* resource_fullpath_, uint16_t* out_geometry_id_);

// resource_pipeline_result_t ui_geometry_resource_manager_release(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, ui_geometry_registry_t* geometry_registry_, uint16_t geometry_id_);

resource_pipeline_result_t ui_geometry_resource_manager_create(const ui_geometry_resource_manager_config_t* config_, renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, ui_geometry_resource_manager_t** out_resource_manager_);
resource_pipeline_result_t ui_geometry_resource_manager_deinitialize(ui_geometry_resource_manager_t* resource_manager_);
resource_pipeline_result_t ui_geometry_resource_manager_resource_import(ui_geometry_resource_manager_t* resource_manager_, const char* resource_name_, const ui_vertex_t* vertices_, size_t vertex_count_, const uint16_t* indices_, size_t index_count_, uint16_t* out_geometry_id_);
resource_pipeline_result_t ui_geometry_resource_manager_resource_acquire(ui_geometry_resource_manager_t* resource_manager_, const char* resource_name_, uint16_t* out_geometry_id_);
resource_pipeline_result_t ui_geometry_resource_manager_resource_release(ui_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_);
resource_pipeline_result_t ui_geometry_resource_manager_resource_exists(ui_geometry_resource_manager_t* resource_manager_, const char* resource_name_, bool* out_exists_);
resource_pipeline_result_t ui_geometry_resource_manager_draw_range_get(ui_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, draw_range_t* out_vertex_range_, draw_range_t* out_index_range_);
resource_pipeline_result_t ui_geometry_resource_manager_vbo_bind(ui_geometry_resource_manager_t* resource_manager_);
resource_pipeline_result_t ui_geometry_resource_manager_ebo_bind(ui_geometry_resource_manager_t* resource_manager_);
resource_pipeline_result_t ui_geometry_resource_manager_vbo_unbind(ui_geometry_resource_manager_t* resource_manager_);
resource_pipeline_result_t ui_geometry_resource_manager_ebo_unbind(ui_geometry_resource_manager_t* resource_manager_);
void ui_geometry_resource_manager_vbo_status_get(const ui_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_);
void ui_geometry_resource_manager_ebo_status_get(const ui_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_);
bool ui_geometry_resource_manager_is_valid(const ui_geometry_resource_manager_t* resource_manager_);

#ifdef __cplusplus
}
#endif
#endif
