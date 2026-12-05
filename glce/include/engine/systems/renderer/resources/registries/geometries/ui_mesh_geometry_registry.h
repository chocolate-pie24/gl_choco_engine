// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup renderer
 *
 * @file ui_mesh_geometry_registry.h
 * @author chocolate-pie24
 * @brief UI Mesh Geometryの登録、検索、利用権管理、
 *        およびResource解放を提供する。
 *
 * @details
 * UI Mesh GeometryのCPU Resourceと対応するVBO Allocationを、
 * Resource NameおよびGeometry IDによって管理するRegistry。
 * Reference Countを使用してResourceの共有と生存期間を管理する。
 *
 * Geometryの生成、GPUへの頂点データの転送は担当しない。
 *
 * @section ui_mesh_geometry_registry_boundary_contract Module Boundary Contract
 *
 * @par Ownership
 * - Registryは登録済みCPU GeometryとResource Nameを所有する。
 * - Registryは登録済みGeometryに対応するVBO Allocationの
 *   解放責務を持つ。
 * - GPU Buffer Manager本体はRegistryが所有しない。
 * - 新規登録成功時、CPU GeometryとVBO Allocationの解放責務は
 *   callerからRegistryへ移転する。
 * - 利用権の取得はResource自体の所有権移転を伴わない。
 *
 * @par Reference Counting
 * - 登録済みResourceごとにReference Countを保持する。
 * - Reference CountはResourceに対する利用権の数を表す。
 * - register()はResourceを新規登録し、最初の利用権を付与する。
 *   新規登録時のReference Countは1とする。
 * - acquire()は登録済みResourceの利用権を追加取得し、
 *   Reference Countを1増加させる。
 * - exists()は登録状態だけを確認し、利用権を取得しない。
 * - 利用権を取得したcallerはrelease()によって返却する責務を持つ。
 * - Reference Countが1以上の間、Resourceの登録状態を維持する。
 * - 最後の利用権が返却された場合、Resourceを解放し、
 *   対応するEntryをEmpty Stateへ戻す。
 * - Registryの終了処理では、残存Reference Countに関係なく、
 *   登録済みResourceを解放する。
 *
 * @par Storage / Lifetime
 * - Registry本体およびEntry配列のstorageは、
 *   callerから提供されたSubsystem Allocatorによって管理される。
 * - Registryはこれらのbacking storageを個別に解放しない。
 * - callerはRegistryの利用期間中、Allocatorのlifetimeを保証する。
 * - VBO Allocationの解放には、対象Allocationを管理する
 *   GPU Buffer Managerを使用する。
 * - callerはVBO Allocationの解放が完了するまで、
 *   対応するGPU Buffer Managerのlifetimeを保証する。
 *
 * @par Resource Identity
 * - Resource NameはRegistry内で一意とする。
 * - 同一Resource Nameの重複登録は許可しない。
 * - Geometry IDはRegistry内でのみ意味を持つ。
 * - Registry間でGeometry IDのidentityは共有しない。
 * - 同一Resourceに対する複数の利用権は同じGeometry IDを共有する。
 * - 最後の利用権の返却により解放されたGeometry IDは、
 *   後の新規登録で再利用される場合がある。
 * - Geometry IDだけでは利用権の保持を証明できない。
 *
 * @par Borrowed View
 * - CPU GeometryおよびDraw Rangeはconst borrowとして提供する。
 * - Borrowの取得では所有権も利用権も移転しない。
 * - callerは借用したResourceを変更・解放してはならない。
 * - 利用権を保持するcallerは、その利用権が有効な間、
 *   対応するResourceへのborrowを利用できる。
 * - callerは利用権の返却後、その利用権に基づくborrowの
 *   利用を終了しなければならない。
 * - 最後の利用権の返却、またはRegistryの終了処理により、
 *   対応するすべてのborrowは無効となる。
 *
 * @par AI支援
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_GEOMETRIES_UI_MESH_GEOMETRY_REGISTRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_GEOMETRIES_UI_MESH_GEOMETRY_REGISTRY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

typedef struct ui_mesh_geometry_registry ui_mesh_geometry_registry_t;   /**< UI描画用ジオメトリレジストリのopaque型 */

typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct ui_mesh_geometry ui_mesh_geometry_t;                     /**< UI描画用ジオメトリのopaque型 */
typedef struct gpu_buffer_range gpu_buffer_range_t;
typedef struct draw_range draw_range_t;
typedef struct gpu_buffer_manager gpu_buffer_manager_t;

/**
 * @brief UI Mesh Geometry Registryを生成する。
 *
 * @par Public API Contract
 * - 最大登録数は1以上UINT16_MAX以下とする。
 * - 出力先はNULLで初期化されている必要がある。
 * - 成功時、指定容量のEntry配列を持つRegistryを生成する。
 * - 生成直後のすべてのEntryはEmpty Stateとし、
 *   Reference Countを0に初期化する。
 * - Registry本体とEntry配列は指定されたSubsystem Allocatorから
 *   確保する。
 * - 回復可能な構築失敗では、今回の構築に伴うAllocatorの
 *   allocation stateをrollbackし、出力先を変更しない。
 * - DATA_CORRUPTED発生時は通常のrollbackを行わない。
 *
 * @param[in] max_geometry_count_ 最大登録可能Geometry数。
 * @param[in,out] allocator_ Registryのstorageを提供するSubsystem Allocator。
 * @param[out] out_registry_ 生成したRegistryを受け取る出力先。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 生成成功。
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数または最大登録数が不正。
 * @retval RESOURCE_REGISTRY_BAD_OPERATION 出力先がNULLでない、
 *         または下位Allocatorのoperationが成立しない。
 * @retval RESOURCE_REGISTRY_OVERFLOW 配列サイズ計算等でoverflowが発生。
 * @retval RESOURCE_REGISTRY_LIMIT_EXCEEDED 下位Allocatorの確保制限を超過。
 * @retval RESOURCE_REGISTRY_NO_MEMORY メモリ確保に失敗。
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED 内部整合性検証またはrollbackに失敗。
 *
 * @pre allocator_は利用可能なSubsystem Allocatorを指していること。
 * @post 成功時、*out_registry_は通常操作に使用できるRegistryを指す。
 */
resource_registry_result_t ui_mesh_geometry_registry_create(size_t max_geometry_count_, subsystem_allocator_t* allocator_, ui_mesh_geometry_registry_t** out_registry_);

void ui_mesh_geometry_registry_deinitialize(ui_mesh_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_);

/**
 * @brief Resource Nameに対応するGeometryの登録状態を確認する。
 *
 * @par Public API Contract
 * - Resource Nameは空文字列ではないNUL終端文字列とする。
 * - 指定されたResource NameをRegistryから検索する。
 * - 登録済みの場合はout_exists_へtrueを出力する。
 * - 未登録の場合はout_exists_へfalseを出力する。
 * - 未登録は正常な検索結果として扱い、SUCCESSを返す。
 * - 本APIは利用権を取得せず、Reference Countを変更しない。
 * - 検索結果によってGeometryの生存期間は保証されない。
 * - 失敗時はout_exists_の値を変更しない。
 *
 * @param[in] registry_ 検索対象のRegistry。
 * @param[in] resource_name_ 検索するResource Name。
 * @param[out] out_exists_ 登録状態を受け取る出力先。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 検索成功。
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数またはResource Nameが不正。
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED Registryの内部整合性検証に失敗。
 *
 * @pre registry_は利用可能状態にあるRegistryを指していること。
 * @pre resource_name_は読み取り可能なNUL終端文字列を指していること。
 * @pre out_exists_は書き込み可能な出力先を指していること。
 *
 * @post 成功時、out_exists_へ登録状態が出力される。
 * @post Registryの登録状態およびReference Countは変更されない。
 */
resource_registry_result_t ui_mesh_geometry_registry_exists(const ui_mesh_geometry_registry_t* registry_, const char* resource_name_, bool* out_exists_);

/**
 * @brief Geometry IDに対応するUI Mesh Geometryを取得する。
 *
 * @par Public API Contract
 * - 指定IDはRegistryの有効範囲内であり、登録済みである必要がある。
 * - 成功時にはRegistryが所有するCPU Geometryへのconst borrowを返す。
 * - Geometryのコピーは生成せず、所有権を移転しない。
 * - 本APIは利用権を新たに付与せず、Reference Countを変更しない。
 * - callerは取得したGeometryを変更・解放してはならない。
 * - 利用権を保持するcallerは、その利用権が有効な間、
 *   取得したborrowを利用できる。
 * - callerは自身の利用権を返却した後、その利用権に基づく
 *   borrowの利用を終了しなければならない。
 * - 最後の利用権の返却、またはRegistryの終了処理によって、
 *   対応するすべてのborrowは無効となる。
 *
 * @param[in] registry_ 検索対象のRegistry。
 * @param[in] geometry_id_ 取得するGeometryのID。
 *
 * @return 成功時はUI Mesh Geometryへのconstポインタ。
 * @return 失敗時はNULL。
 *
 * @pre registry_は利用可能状態にあるRegistryを指していること。
 */
const ui_mesh_geometry_t* ui_mesh_geometry_registry_geometry_get(const ui_mesh_geometry_registry_t* registry_, uint16_t geometry_id_);

resource_registry_result_t ui_mesh_geometry_registry_draw_range_get(const ui_mesh_geometry_registry_t* registry_, uint16_t geometry_id_, draw_range_t* out_vertex_range_, draw_range_t* out_index_range_);

/**
 * @brief 登録済みUI Mesh Geometryの利用権を取得する。
 *
 * @par Public API Contract
 * - Resource Nameは空文字列ではないNUL終端文字列とする。
 * - 指定されたResource Nameが登録済みである必要がある。
 * - 未登録の場合はBAD_OPERATIONを返す。
 * - 登録済みResourceのReference Countを1増加させる。
 * - Reference CountがUINT16_MAXに達している場合は
 *   LIMIT_EXCEEDEDを返し、利用権を取得しない。
 * - 成功時、対応するGeometry IDをout_geometry_id_へ出力する。
 * - 成功時、callerは対象Resourceの利用権を1つ取得する。
 * - callerは取得した利用権をrelease()によって返却する責務を持つ。
 * - Resourceの新規登録、コピー、所有権移転は行わない。
 *
 * @par Failure Contract
 * - 失敗時、Reference Countおよびout_geometry_id_の値を変更しない。
 * - DATA_CORRUPTEDの場合、Registryの内部整合性は保証されない。
 *
 * @param[in,out] registry_ 利用権を取得するRegistry。
 * @param[in] resource_name_ 利用権を取得するResource Name。
 * @param[out] out_geometry_id_ 対応するGeometry IDの出力先。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 利用権の取得成功。
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数またはResource Nameが不正。
 * @retval RESOURCE_REGISTRY_BAD_OPERATION 指定されたResource Nameが未登録。
 * @retval RESOURCE_REGISTRY_LIMIT_EXCEEDED Reference Countが上限に達している。
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED Registryの内部整合性検証、
 *         またはGeometry IDの内部表現に異常がある。
 *
 * @pre registry_は利用可能状態にあるRegistryを指していること。
 * @pre resource_name_は読み取り可能なNUL終端文字列を指していること。
 * @pre out_geometry_id_は書き込み可能な出力先を指していること。
 *
 * @post 成功時、対象ResourceのReference Countが1増加する。
 * @post 成功時、out_geometry_id_には対象ResourceのGeometry IDが格納される。
 * @post Resource自体の所有権および登録状態は変更されない。
 */
resource_registry_result_t ui_mesh_geometry_registry_acquire(ui_mesh_geometry_registry_t* registry_, const char* resource_name_, uint16_t* out_geometry_id_);

// 成功時、*geometry_をNULLにし、vertex_range_, index_rangeをゼロ初期化する。
resource_registry_result_t ui_mesh_geometry_registry_register(ui_mesh_geometry_registry_t* registry_, const char* resource_name_, ui_mesh_geometry_t** geometry_, gpu_buffer_range_t* vertex_range_, gpu_buffer_range_t* index_range_, uint16_t* out_geometry_id_);

resource_registry_result_t ui_mesh_geometry_registry_release(ui_mesh_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, uint16_t geometry_id_);

/**
 * @brief UI Mesh Geometry Registryのcanonical validityを判定する。
 *
 * @par Validation Scope
 * 以下の条件を検証する。
 * - RegistryのポインタがNULLではない。
 * - 最大登録数が1以上UINT16_MAX以下である。
 * - Entry配列のポインタがNULLではない。
 * - すべてのEntryがEmpty StateまたはRegistered Stateの
 *   いずれかとして整合している。
 *
 * Empty State:
 * - Reference Countが0である。
 * - Resource NameとCPU GeometryのポインタがNULLである。
 * - VBO Allocation Descriptorの各フィールドがゼロ状態である。
 *
 * Registered State:
 * - Reference Countが1以上である。
 * - Resource NameとCPU GeometryのポインタがNULLではない。
 * - Resource NameがGeneral Allocator管理下の
 *   current live allocationである。
 * - Resource NameがvalidなChoco Stringであり、空文字列ではない。
 * - CPU GeometryがGeneral Allocator管理下の
 *   current live allocationである。
 * - CPU Geometryがcanonical validityを満たす。
 * - VBO Rangeがcanonical validityを満たす。
 *
 * Reference CountとResourceの登録状態に矛盾があるEntry、
 * またはEmpty / Registeredのどちらにも該当しないEntryは
 * invalidとする。
 *
 * Resource Nameの一意性、CPU GeometryとVBO Rangeの頂点数の一致、
 * CPU GeometryのデータサイズとVBO Allocation Sizeの関係、
 * VBO Allocationの実在性、Registry本体とEntry配列の
 * backing storageのallocation-level validity、
 * およびAllocatorの内部状態は検証対象に含まない。
 *
 * 本APIはRegistryの状態を変更しない。
 *
 * @param[in] registry_ 検証対象のRegistry。
 *
 * @retval true すべてのcanonical invariantを満たす。
 * @retval false いずれかのcanonical invariantを満たさない。
 *
 * @pre NULL以外のregistry_を指定する場合、Registry、Entry配列、
 *      およびEntryが参照するResourceのstorageは、
 *      検証処理に必要な範囲で読み取り可能であること。
 */
bool ui_mesh_geometry_registry_is_valid(const ui_mesh_geometry_registry_t* registry_);

#ifdef __cplusplus
}
#endif
#endif
