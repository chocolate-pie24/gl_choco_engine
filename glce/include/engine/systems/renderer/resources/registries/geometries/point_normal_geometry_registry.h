// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup renderer
 *
 * @file point_normal_geometry_registry.h
 * @author chocolate-pie24
 * @brief Point Normal Geometryの登録、検索、利用権管理、およびResource解放を提供する。
 *
 * @details
 * Point Normal GeometryのCPU Resourceと対応するVBO Allocationを、
 * Resource NameおよびGeometry IDによって管理するRegistry。
 * Reference Countを使用してResourceの共有と生存期間を管理する。
 *
 * @section point_normal_geometry_registry_boundary_contract Module Boundary Contract
 *
 * @par Ownership
 * - Registryは登録済みCPU GeometryとResource Nameを所有する。
 * - Registryは登録済みGeometryに対応するVBO Allocationの解放責務を持つ。
 * - 新規登録成功時、CPU GeometryとVBO Allocationの解放責務はcallerからRegistryへ移転する。
 * - 利用権の取得はResource自体の所有権移転を伴わない。
 *
 * @par Reference Counting
 * - 登録済みResourceごとにReference Countを保持する。
 * - Reference Countは、Resourceに対する利用権の数を表す。
 * - register()はResourceを新規登録し、最初の利用権を付与する。新規登録時のReference Countは1とする。
 * - acquire()は登録済みResourceの利用権を追加取得し、Reference Countを1増加させる。
 * - exists()は登録状態だけを確認し、利用権を取得しない。
 * - 利用権を取得したcallerはrelease()によって返却する責務を持つ。
 * - Reference Countが1以上の間、Resourceの登録状態を維持する。
 * - 最後の利用権が返却された場合、Resourceを解放し、対応するEntryをEmpty Stateへ戻す。
 * - Registryの終了処理では、残存Reference Countに関係なく、登録済みResourceを解放する。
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
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_GEOMETRIES_POINT_NORMAL_GEOMETRY_REGISTRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_GEOMETRIES_POINT_NORMAL_GEOMETRY_REGISTRY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

typedef struct point_normal_geometry_registry point_normal_geometry_registry_t; /**< 単色ライティング描画用ジオメトリレジストリのopaque型 */

typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct point_normal_geometry point_normal_geometry_t;                   /**< 単色ライティング描画用ジオメトリのopaque型 */
typedef struct draw_range draw_range_t;
typedef struct gpu_buffer_manager gpu_buffer_manager_t;
typedef struct aabb_3d aabb_3d_t;

resource_registry_result_t point_normal_geometry_registry_create(size_t max_geometry_count_, subsystem_allocator_t* allocator_, point_normal_geometry_registry_t** out_registry_);

resource_registry_result_t point_normal_geometry_registry_deinitialize(point_normal_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_);

resource_registry_result_t point_normal_geometry_registry_exists(point_normal_geometry_registry_t* registry_, const char* resource_name_, bool* out_exists_);

resource_registry_result_t point_normal_geometry_registry_exists_by_id(point_normal_geometry_registry_t* registry_, uint16_t geometry_id_, bool* out_exists_);

resource_registry_result_t point_normal_geometry_registry_draw_range_get(const point_normal_geometry_registry_t* registry_, uint16_t geometry_id_, draw_range_t* out_draw_range_);

resource_registry_result_t point_normal_geometry_registry_local_aabb_get(const point_normal_geometry_registry_t* registry_, uint16_t geometry_id_, aabb_3d_t* out_aabb_3d_);

resource_registry_result_t point_normal_geometry_registry_resource_name_get(const point_normal_geometry_registry_t* registry_, uint16_t geometry_id_, const char** out_resource_name_);

resource_registry_result_t point_normal_geometry_registry_acquire(point_normal_geometry_registry_t* registry_, const char* resource_name_, uint16_t* out_geometry_id_);

resource_registry_result_t point_normal_geometry_registry_register(point_normal_geometry_registry_t* registry_, const char* resource_name_, point_normal_geometry_t** geometry_, uint16_t* out_geometry_id_);

resource_registry_result_t point_normal_geometry_registry_release(point_normal_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_, uint16_t geometry_id_);

bool point_normal_geometry_registry_is_valid(const point_normal_geometry_registry_t* registry_);

#ifdef __cplusplus
}
#endif
#endif
