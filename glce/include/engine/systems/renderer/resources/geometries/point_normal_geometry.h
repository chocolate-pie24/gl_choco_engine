// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @file point_normal_geometry.h
 * @author chocolate-pie24
 * @brief untextured mesh描画に使用するCPU側geometry resourceを扱うopaque objectと操作を提供する
 *
 * @details
 * Point Normal Geometry moduleは、三角形meshを構成する頂点座標および法線情報をCPU側で保持する
 * `point_normal_geometry_t`と、そのlifetime管理およびgeometry data参照機能を提供する。
 *
 * `point_normal_geometry_t`は内部表現を公開しないopaque objectであり、
 * create成功後はuntextured mesh描画に使用可能な完成済みCPU geometry resourceとして扱う。
 *
 * Point Normal Geometryはmeshの幾何情報を扱い、
 * materialやその他のrendering stateは所有しない。
 *
 * @section point_normal_geometry_boundary_contract Module Boundary Contract
 *
 * - `point_normal_geometry_t`はopaque typeとして公開し、内部表現をmodule外部へ公開しない。
 * - Point Normal Geometry moduleは`point_normal_geometry_t` object自身と、
 *   そのgeometryを構成するCPU側vertex dataのownershipおよびlifetimeを管理する。
 * - callerはPoint Normal Geometry moduleが所有するinternal resourceを直接変更または解放しない。
 * - module APIへ渡す`point_normal_geometry_t*`は、
 *   Point Normal Geometry moduleによって生成され、lifetime中にあるobjectを参照するものとする。
 *
 * - create成功時に公開される`point_normal_geometry_t`は、
 *   point-normal geometryとして通常利用可能な完成済みresourceを表す。
 * - publicなpartial initialization stateは持たない。
 * - create失敗時には`point_normal_geometry_t`のownershipをcallerへ移転しない。
 *
 * - geometry生成元としてcallerから渡されるvertex dataは、
 *   callerがownershipを保持する。
 * - Point Normal Geometry moduleは生成元resourceのownershipを取得せず、
 *   完成したgeometryが必要とするCPU側vertex dataを自身のownershipとして保持する。
 *
 * - 外部sourceから取得したfloating-point dataについては、
 *   Loader等のupstream trust boundaryでGLCE内部representationとして受理するために
 *   必要なvalidationが完了していることを前提とする。
 * - Point Normal Geometry moduleはexternal dataをtrusted internal representationへ
 *   昇格させるboundaryとしては扱わない。
 *
 * - moduleから公開されるCPU側vertex dataへの参照はborrowed viewとして扱う。
 * - borrowed vertex dataのownershipはPoint Normal Geometry moduleに残り、
 *   callerはそのstorageを変更または解放しない。
 * - borrowed viewは、そのownerである`point_normal_geometry_t`のlifetime終了後には使用しない。
 *
 * @par AI支援:
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_GEOMETRIES_POINT_NORMAL_GEOMETRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_GEOMETRIES_POINT_NORMAL_GEOMETRY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"

typedef struct point_normal_geometry point_normal_geometry_t;   /**< point_normal_geometryモジュール内部状態管理構造体 */

typedef struct gpu_buffer_manager gpu_buffer_manager_t;
typedef struct point_normal_vertex point_normal_vertex_t;
typedef struct aabb_3d aabb_3d_t;
typedef struct draw_range draw_range_t;

geometry_result_t point_normal_geometry_create_from_vertices(gpu_buffer_manager_t* vbo_manager_, size_t vertex_count_, const point_normal_vertex_t* vertices_, bool create_aabb_, point_normal_geometry_t** out_geometry_);

geometry_result_t point_normal_geometry_destroy(gpu_buffer_manager_t* vbo_manager_, point_normal_geometry_t** geometry_);

geometry_result_t point_normal_geometry_local_aabb_get(const point_normal_geometry_t* geometry_, aabb_3d_t* out_aabb_);

geometry_result_t point_normal_geometry_draw_range_get(const point_normal_geometry_t* geometry_, draw_range_t* out_draw_range_);

bool point_normal_geometry_is_valid(const point_normal_geometry_t* geometry_);

#ifdef __cplusplus
}
#endif
#endif
