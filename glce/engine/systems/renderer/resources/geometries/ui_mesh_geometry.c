// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup resource
 *
 * @file ui_mesh_geometry.c
 * @author chocolate-pie24
 * @brief ui_meshシェーダーが描画する形状データのCPU側リソースを操作するモジュールAPIの実装
 *
 * @note ui_mesh_shader: 2D矩形領域にテクスチャを貼った描画を行う, 描画単位は矩形領域ごとに描画する
 * @note ui_mesh_geometryは矩形領域のテクスチャuv座標、矩形領域座標のみを保持する
 *
 * @date 2026-06-12
 *
 */
#include "engine/systems/renderer/resources/geometries/ui_mesh_geometry.h"

#include <stddef.h>
#include <stdint.h>

#include "config/build_config.h"

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_err_utils.h"

/*
 * Module Internal Contract
 *
 * Canonical state:
 * - vertex_countは6である。
 * - 1つのui_mesh_geometry_tは1つのUI imageに対応し、
 *   2枚の三角形で構成される1つの矩形領域を表す。
 * - vertex_count * sizeof(ui_vertex_t)はsize_tで表現可能である。
 * - verticesはNULLではない。
 * - verticesはvertex_count個のui_vertex_tを保持可能な連続storageを参照する。
 * - verticesに格納される各ui_vertex_tはcanonical stateを満たす。
 *
 * Representation / Ownership:
 * - verticesが指すstorageはGeneral Allocatorから取得したlive allocationである。
 * - UI Mesh Geometry moduleはverticesのownershipを単独で保持し、
 *   geometry objectのlifetimeとともにそのstorageのlifetimeを管理する。
 * - ui_mesh_geometry_t object自身とverticesが指すvertex storageは、
 *   それぞれ独立したallocationとして保持する。
 *
 * AI支援:
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */

/*
 * Module Validation Policy
 *
 * - ValidationはModule Internal Contractで定義したcanonical stateを基準として行う。
 *
 * - private shallow validatorは、ui_mesh_geometry_t自身のroot fieldと、
 *   root field間のlocal structural relationを検証する。
 * - shallow validatorはvertex_countが6であること、
 *   vertex array sizeがsize_tで表現可能であること、
 *   およびvertices != NULLであることを確認する。
 * - shallow validationではverticesが指すstorageをdereferenceせず、
 *   owned vertex elementのsemantic validationも行わない。
 *
 * - canonical validatorはowned verticesを走査する前に、
 *   General Allocator上のcurrent allocationであることを
 *   general_allocator_ptr_is_allocated()によって確認する。
 * - root structural conditionおよびallocation validityを確認した後、
 *   owned vertex arrayの各要素についてui_vertex_is_valid()へvalidationを委譲し、
 *   ui_vertex_tとしてのcanonical validityを確認する。
 *
 * - canonical validatorは、引数として渡されたui_mesh_geometry_t自身の
 *   allocation validityを検証しない。
 *   ui_mesh_geometry_tをowned pointerとして保持するownerが存在する場合、
 *   そのstorage validityはowner側のownership closureとして扱う。
 *
 * - 現在のcanonical validatorは、verticesがGeneral Allocator上の
 *   current allocationであることまでを確認する。
 * - verticesのactual allocation rangeと
 *   vertex_count * sizeof(ui_vertex_t)の整合性は現在検証しない。
 * - ownership closureおよびmemory safetyをより厳密に検証する必要が生じた場合は、
 *   General Allocatorのallocation informationを利用して、
 *   vertex array sizeとのrange relationをcanonical validationへ追加することを検討する。
 *
 * - UI Mesh Geometry moduleはexternal data(外部ファイルやネットワーク経由から取得したデータ)を
 *   trusted internal representationへ昇格させるtrust boundaryとして扱わない。
 * - 外部source由来のfloating-point dataについては、
 *   Loader等のupstream trust boundaryで必要なfinite validationが完了していることを前提とし、
 *   本moduleではfinite性だけを目的としたsource arrayの全要素validationを重複して行わない。
 *
 * - caller-providedなarrayについて、pointer、element count、
 *   size calculation等のcontainer / arrayとしてのstructural conditionは、
 *   そのarrayを走査するUI Mesh Geometry operationが必要に応じて検証する。
 * - array element固有のsemantic validityについては、
 *   そのsemanticを実際にconsumeするoperationがvalidation responsibilityを持つ。
 * - element固有のsemantic operationを別moduleへ委譲する場合は、
 *   そのsemantic validationもsemantic ownerである委譲先moduleへ委譲し、
 *   UI Mesh Geometry側では同一semanticを重複して検証しない。
 * - 本module内でsource elementをcopyするだけで、そのelement固有のsemanticを
 *   operation結果の判断に使用しない場合は、
 *   upstream boundaryで成立済みのsemantic contractを前提として処理する。
 *
 * - explicit canonical validatorのvalidation semanticsはBUILD_MODEによって変更しない。
 * - public API内部でcanonical validatorをautomaticに実行するかどうかは、
 *   各operationがconsumeするstate、relation、memory safetyおよび
 *   lifecycle transitionに基づいてAPIごとに決定する。
 *
 * - validatorは対象stateを変更せず、resource allocation、repair、log出力等の
 *   observable side effectを発生させない。
 * - validation failure時はfalseを返す。
 *
 * AI支援:
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */

// ============================================================
// Private Type Definitions
// ============================================================
/**
 * @brief ui_mesh_geometry内部状態管理構造体
 *
 */
struct ui_mesh_geometry {
    size_t vertex_count;        /**< ui_mesh_geometryが所有する頂点数(当面は1矩形領域のみなので、三角形2枚分で頂点数は4固定) */
    ui_vertex_t* vertices;      /**< ui_mesh_geometryが所有する頂点配列 */

    size_t index_count;
    uint16_t* indices;
};

// ============================================================
// Public API
// ============================================================

geometry_result_t ui_mesh_geometry_create_from_indexed_data(size_t vertex_count_, const ui_vertex_t* vertices_, size_t index_count_, const uint16_t* indices_, ui_mesh_geometry_t** out_geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    ui_mesh_geometry_t* tmp_geometry = NULL;
    ui_vertex_t* tmp_vertices = NULL;
    uint16_t* tmp_indices = NULL;

    size_t vertex_allocation_size = 0;
    size_t index_allocation_size = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(indices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_geometry_, ret, GEOMETRY_BAD_OPERATION);
    if(4 != vertex_count_ || 6 != index_count_) {
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_create_from_indexed_data(%s) - Provided vertex_count_ or index_count_ is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(vertex_count_, sizeof(ui_vertex_t), &vertex_allocation_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("ui_mesh_geometry_create_from_indexed_data(%s) - CPU-side vertex array size overflow. vertex_count = %zu, vertex_size = %zu.", geometry_result_to_str(ret), vertex_count_, sizeof(ui_vertex_t));
        goto cleanup;
    }
    if(!size_mul_checked(index_count_, sizeof(uint16_t), &index_allocation_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("ui_mesh_geometry_create_from_indexed_data(%s) - CPU-side index array size overflow. index_count = %zu, index_size = %zu.", geometry_result_to_str(ret), index_count_, sizeof(uint16_t));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
#if ENABLE_VALID_DEEP == 1
    for(size_t i = 0; i != index_count_; ++i) {
        if(indices_[i] >= vertex_count_) {
            ret = GEOMETRY_INVALID_ARGUMENT;
            ERROR_MESSAGE("ui_mesh_geometry_create_from_indexed_data(%s) - Index is out of vertex range.", geometry_result_to_str(ret));
            goto cleanup;
        }
    }
#endif
#endif

    // Prepare.
    // 一時リソース確保
    ret_general_allocator = general_allocator_allocate(sizeof(ui_mesh_geometry_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_geometry);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("ui_mesh_geometry_create_from_indexed_data(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(vertex_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_vertices);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("ui_mesh_geometry_create_from_indexed_data(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(index_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_indices);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("ui_mesh_geometry_create_from_indexed_data(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    // 頂点情報, index情報コピー
    for(size_t i = 0; i != vertex_count_; ++i) {
        tmp_vertices[i] = vertices_[i];
    }
    for(size_t i = 0; i != index_count_; ++i) {
        tmp_indices[i] = indices_[i];
    }

    // geometry初期化
    tmp_geometry->vertices = tmp_vertices;
    tmp_geometry->vertex_count = vertex_count_;
    tmp_geometry->index_count = index_count_;
    tmp_geometry->indices = tmp_indices;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_is_valid(tmp_geometry)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_create_from_indexed_data(%s) - Result validation failed for 'tmp_geometry'.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_geometry_ = tmp_geometry;
    tmp_geometry = NULL;
    tmp_vertices = NULL;
    tmp_indices = NULL;

    ret = GEOMETRY_SUCCESS;

cleanup:
    if(GEOMETRY_DATA_CORRUPTED != ret) {
        if(NULL != tmp_indices) {
            general_allocator_free((void**)&tmp_indices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
        }
        if(NULL != tmp_vertices) {
            general_allocator_free((void**)&tmp_vertices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
        }
        if(NULL != tmp_geometry) {
            general_allocator_free((void**)&tmp_geometry, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
        }
    }
    return ret;
}

// ui_mesh_geometry_destroy Validation Policy
//
// - geometry_ == NULLまたは*geometry_ == NULLはno-opとして扱う。
//
// - DEBUG_BUILD / TEST_BUILDではresource release開始前に
//   ui_mesh_geometry_is_valid()を実行し、
//   canonical Precondition validationを行う。
// - canonical validationに失敗した場合はsuspectなowned vertex storageを辿らず、
//   vertex storageおよびui_mesh_geometry_t storageのfreeを行わない。
// - RELEASE_BUILDではautomatic canonical validationを行わず、
//   Module Internal Contractが成立していることを前提としてdestroyを実行する。
//
// - owned vertex storageおよびui_mesh_geometry_t自身のstorage releaseは
//   General Allocatorへ委譲する。
// - destroyによってobject lifetimeが終了するため、
//   Postcondition validationは行わない。
//
// AI支援:
// - 本セクションはChatGPTを用いて草案を作成し、
//   プロジェクト作成者が実装との整合性を確認・修正した。
// - 実装コードはプロジェクト作成者が作成した。
void ui_mesh_geometry_destroy(ui_mesh_geometry_t** geometry_) {
    if(NULL == geometry_) {
        return;
    }
    if(NULL == *geometry_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_is_valid(*geometry_)) {
        ERROR_MESSAGE("ui_mesh_geometry_destroy(%s) - Provided geometry_ is corrupted.", geometry_result_to_str(GEOMETRY_DATA_CORRUPTED));
        return;
    }
#endif

    general_allocator_free((void**)&(*geometry_)->vertices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    general_allocator_free((void**)&(*geometry_)->indices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    general_allocator_free((void**)geometry_, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
}

geometry_result_t ui_mesh_geometry_vertices_get(const ui_mesh_geometry_t* geometry_, const ui_vertex_t** out_vertices_, size_t* out_vertex_count_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_vertices_, ret, GEOMETRY_BAD_OPERATION);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertex_count_, ret, GEOMETRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_is_valid(geometry_)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_vertices_get(%s) - Precondition validation failed for 'geometry_'.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_vertices_ = geometry_->vertices;
    *out_vertex_count_ = geometry_->vertex_count;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

geometry_result_t ui_mesh_geometry_indices_get(const ui_mesh_geometry_t* geometry_, const uint16_t** out_indices_, size_t* out_index_count_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_indices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_indices_, ret, GEOMETRY_BAD_OPERATION);
    IF_ARG_NULL_GOTO_CLEANUP(out_index_count_, ret, GEOMETRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_is_valid(geometry_)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_indices_get(%s) - Precondition validation failed for 'geometry_'.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_indices_ = geometry_->indices;
    *out_index_count_ = geometry_->index_count;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

bool ui_mesh_geometry_is_valid(const ui_mesh_geometry_t* geometry_) {
    size_t allocation_size = 0;

    if(NULL == geometry_) {
        return false;
    }
    if(4 != geometry_->vertex_count || 6 != geometry_->index_count) {
        return false;
    }
    if(!size_mul_checked(geometry_->vertex_count, sizeof(ui_vertex_t), &allocation_size)) {
        return false;
    }
    if(!size_mul_checked(geometry_->index_count, sizeof(uint16_t), &allocation_size)) {
        return false;
    }
    if(NULL == geometry_->vertices || NULL == geometry_->indices) {
        return false;
    }

#if ENABLE_VALID_DEEP == 1
    if(!general_allocator_ptr_is_allocated((const void*)geometry_->vertices)) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated((const void*)geometry_->indices)) {
        return false;
    }
    for(size_t i = 0; i != geometry_->vertex_count; ++i) {
        if(!ui_vertex_is_valid(&geometry_->vertices[i])) {
            return false;
        }
    }
    for(size_t i = 0; i != geometry_->index_count; ++i) {
        if(geometry_->indices[i] >= geometry_->vertex_count) {
            return false;
        }
    }
#endif
    return true;
}
