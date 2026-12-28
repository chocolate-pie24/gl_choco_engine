// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup renderer
 *
 * @file point_normal_geometry_resource_manager.h
 * @author chocolate-pie24
 * @brief Point Normal Geometryの生成、GPU頂点データ転送、
 *        Registry登録および利用権返却を提供する。
 *
 * @details
 * ASCII STLファイルから頂点座標と法線情報を読み込み、
 * CPU Geometryの生成、GPU Buffer Managerへの頂点データ転送、
 * Geometry Registryへの登録を一連のOperationとして実行する。
 *
 * 本PipelineはResourceの生成・登録手順を調整するものであり、
 * 登録済みResourceやGPU Buffer Manager自体を恒久的に所有しない。
 *
 * @section point_normal_geometry_resource_manager_boundary_contract Module Boundary Contract
 *
 * @par Resource Ownership
 * - ASCII STLファイルの読み込みと頂点データの生成は
 *   STL ASCII Loaderへ委譲する。
 * - CPU Geometryの生成はPoint Normal Geometry Moduleへ委譲する。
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
 * @par File Loading / Trust Boundary
 * - 入力ファイルはASCII STL形式とする。
 * - Binary STL形式は本Pipelineの対応対象に含まない。
 * - ファイルのsyntax、triangle構造、頂点座標、
 *   法線情報のsemantic validityはSTL ASCII Loaderが検証する。
 * - Loaderの成功によって、取得した頂点配列は
 *   trusted internal representationとして受理される。
 * - 本PipelineはLoaderのsemantic validationを重複しない。
 * - 入力ファイルおよびFile Pathのownershipは取得しない。
 *
 * @par Temporary Vertex Storage
 * - STL ASCII Loaderはpoint_normal_vertex_tの配列を生成する。
 * - 頂点配列はGeneral Allocatorから確保され、
 *   ownershipはLoaderから本Operationへ移転する。
 * - CPU GeometryはLoaderが返した頂点配列をコピーして生成する。
 * - VBOへの頂点データ転送にもLoaderが返した配列を使用する。
 * - CPU Geometryの生成とVBO転送が完了した後、
 *   一時頂点配列をGeneral Allocatorへ返却する。
 * - Loaderが返した頂点配列のownershipは
 *   Geometry Registryへ移転しない。
 *
 * @par Geometry Construction
 * - 頂点データはpoint_normal_vertex_tによって表現する。
 * - 各頂点は位置情報と法線情報を保持する。
 * - 3頂点を1つの三角形として扱う。
 * - CPU Geometryの頂点数は正の3の倍数とする。
 * - 頂点数のsemantic validityはPoint Normal Geometry Moduleが所有する。
 * - CPU GeometryはMaterial Resourceを所有しない。
 *
 * @par VBO Allocation / Draw Range
 * - VBOへの書込サイズはvertex_count * sizeof(point_normal_vertex_t)とする。
 * - VBO Allocation Offsetはsizeof(point_normal_vertex_t)で割り切れる必要がある。
 * - Draw Rangeの開始頂点は、Allocation Offset / sizeof(point_normal_vertex_t)として算出する。
 * - callerは、base_alignがsizeof(point_normal_vertex_t)に設定されたGPU Buffer Managerを提供しなければならない。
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
 *   本Operationが所有する一時頂点配列、CPU Geometry、
 *   およびVBO Allocationを解放する。
 * - VBO Allocationのrollbackに失敗した場合は
 *   DATA_CORRUPTEDとして扱う。
 * - DATA_CORRUPTED発生時は、所有関係や内部状態を
 *   安全に判断できない可能性があるため、
 *   通常のcleanupによる解放を行わない。
 * - Import失敗時はGeometry IDを出力しない。
 * - Registryへの登録成功後は、Resourceの解放を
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
 *
 * @date 2026-06-30
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_POINT_NORMAL_GEOMETRY_RESOURCE_MANAGER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_POINT_NORMAL_GEOMETRY_RESOURCE_MANAGER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct point_normal_geometry_resource_manager point_normal_geometry_resource_manager_t;

typedef struct point_normal_vertex point_normal_vertex_t;
typedef struct renderer_backend_context renderer_backend_context_t;
typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct gpu_buffer_manager_status gpu_buffer_manager_status_t;
typedef struct aabb_3d aabb_3d_t;
typedef struct draw_range draw_range_t;

typedef struct point_normal_geometry_resource_manager_config {
    size_t max_geometry_count;      /**< 最大登録Geometry数 */
    size_t triangle_capacity;       /**< VBOに格納可能な総Triangle数 */
    size_t max_allocation_count;    /**< 最大同時GPU Allocation数 */
} point_normal_geometry_resource_manager_config_t;

resource_pipeline_result_t point_normal_geometry_resource_manager_create(const point_normal_geometry_resource_manager_config_t* config_, renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, point_normal_geometry_resource_manager_t** out_resource_manager_);

resource_pipeline_result_t point_normal_geometry_resource_manager_deinitialize(point_normal_geometry_resource_manager_t* resource_manager_);

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_import(point_normal_geometry_resource_manager_t* resource_manager_, const char* resource_name_, const point_normal_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, uint16_t* out_geometry_id_);

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_acquire(point_normal_geometry_resource_manager_t* resource_manager_, const char* resource_name_, uint16_t* out_geometry_id_);

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_release(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_);

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_exists(point_normal_geometry_resource_manager_t* resource_manager_, const char* resource_name_, bool* out_exists_);

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_exists_by_id(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, bool* out_exists_);

resource_pipeline_result_t point_normal_geometry_resource_manager_draw_range_get(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, draw_range_t* out_draw_range_);

resource_pipeline_result_t point_normal_geometry_resource_manager_local_aabb_get(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, aabb_3d_t* out_aabb_3d_);

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_name_get(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, const char** out_resource_name_);

resource_pipeline_result_t point_normal_geometry_resource_manager_vbo_bind(point_normal_geometry_resource_manager_t* resource_manager_);

resource_pipeline_result_t point_normal_geometry_resource_manager_vbo_unbind(point_normal_geometry_resource_manager_t* resource_manager_);

void point_normal_geometry_resource_manager_vbo_status_get(const point_normal_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_);

bool point_normal_geometry_resource_manager_is_valid(const point_normal_geometry_resource_manager_t* resource_manager_);

#ifdef __cplusplus
}
#endif
#endif
