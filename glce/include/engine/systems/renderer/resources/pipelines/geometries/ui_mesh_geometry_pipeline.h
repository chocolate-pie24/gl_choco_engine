// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup renderer
 *
 * @file ui_mesh_geometry_pipeline.h
 * @author chocolate-pie24
 * @brief UI Mesh Geometryの生成、GPU頂点データ転送、
 *        Registry登録および利用権返却を提供する。
 *
 * @details
 * UI Geometry Configuration Fileから矩形の構成情報を読み込み、
 * UI Mesh Geometryの生成、GPU Buffer Managerへの頂点データ転送、
 * Geometry Registryへの登録を一連のOperationとして実行する。
 *
 * 本PipelineはResourceの生成・登録手順を調整するものであり、
 * 登録済みResourceやGPU Buffer Manager自体を恒久的に所有しない。
 *
 * @section ui_mesh_geometry_pipeline_boundary_contract Module Boundary Contract
 *
 * @par Resource Ownership
 * - UI Geometry Configuration Fileの読み込みと解析は
 *   UI Geometry Config Loaderへ委譲する。
 * - CPU Geometryの生成はUI Mesh Geometry Moduleへ委譲する。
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
 * - 1つのUI Mesh Geometryは1つの矩形領域を表す。
 * - 矩形領域は2枚の三角形、合計6頂点で構成する。
 * - 矩形の幅と高さには、読み込んだicon_widthと
 *   icon_heightを使用する。
 * - 頂点位置とTexture UV座標を構築し、
 *   ui_mesh_geometry_create_from_indexed_data()へ渡す。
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
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_UI_MESH_GEOMETRY_PIPELINE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_GEOMETRIES_UI_MESH_GEOMETRY_PIPELINE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct gpu_buffer_manager gpu_buffer_manager_t;
typedef struct ui_mesh_geometry_registry ui_mesh_geometry_registry_t; /**< UI描画用ジオメトリレジストリのopaque型 */

resource_pipeline_result_t ui_mesh_geometry_pipeline_import_from_file(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, ui_mesh_geometry_registry_t* geometry_registry_, const char* resource_name_, const char* resource_fullpath_, uint16_t* out_geometry_id_);

resource_pipeline_result_t ui_mesh_geometry_pipeline_release(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, ui_mesh_geometry_registry_t* geometry_registry_, uint16_t geometry_id_);

#ifdef __cplusplus
}
#endif
#endif
