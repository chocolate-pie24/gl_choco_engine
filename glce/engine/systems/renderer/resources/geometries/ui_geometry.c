// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup resource
 *
 * @file ui_geometry.c
 * @author chocolate-pie24
 * @brief ui_meshシェーダーが描画する形状データのCPU側リソースを操作するモジュールAPIの実装
 *
 * @note ui_mesh_shader: 2D矩形領域にテクスチャを貼った描画を行う, 描画単位は矩形領域ごとに描画する
 * @note ui_geometryは矩形領域のテクスチャuv座標、矩形領域座標のみを保持する
 *
 * @date 2026-06-12
 *
 */
#include "engine/systems/renderer/resources/geometries/ui_geometry.h"

#include <stddef.h>
#include <stdint.h>

#include "config/build_config.h"

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_err_utils.h"

/*
 * Module Internal Contract
 *
 * Canonical state:
 * - vertex_countは6である。
 * - 1つのui_geometry_tは1つのUI imageに対応し、
 *   2枚の三角形で構成される1つの矩形領域を表す。
 * - vertex_count * sizeof(ui_vertex_t)はsize_tで表現可能である。
 * - verticesはNULLではない。
 * - verticesはvertex_count個のui_vertex_tを保持可能な連続storageを参照する。
 * - verticesに格納される各ui_vertex_tはcanonical stateを満たす。
 *
 * Representation / Ownership:
 * - verticesが指すstorageはGeneral Allocatorから取得したlive allocationである。
 * - UI Geometry moduleはverticesのownershipを単独で保持し、
 *   geometry objectのlifetimeとともにそのstorageのlifetimeを管理する。
 * - ui_geometry_t object自身とverticesが指すvertex storageは、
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
 * - private shallow validatorは、ui_geometry_t自身のroot fieldと、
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
 * - canonical validatorは、引数として渡されたui_geometry_t自身の
 *   allocation validityを検証しない。
 *   ui_geometry_tをowned pointerとして保持するownerが存在する場合、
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
 * - UI Geometry moduleはexternal data(外部ファイルやネットワーク経由から取得したデータ)を
 *   trusted internal representationへ昇格させるtrust boundaryとして扱わない。
 * - 外部source由来のfloating-point dataについては、
 *   Loader等のupstream trust boundaryで必要なfinite validationが完了していることを前提とし、
 *   本moduleではfinite性だけを目的としたsource arrayの全要素validationを重複して行わない。
 *
 * - caller-providedなarrayについて、pointer、element count、
 *   size calculation等のcontainer / arrayとしてのstructural conditionは、
 *   そのarrayを走査するUI Geometry operationが必要に応じて検証する。
 * - array element固有のsemantic validityについては、
 *   そのsemanticを実際にconsumeするoperationがvalidation responsibilityを持つ。
 * - element固有のsemantic operationを別moduleへ委譲する場合は、
 *   そのsemantic validationもsemantic ownerである委譲先moduleへ委譲し、
 *   UI Geometry側では同一semanticを重複して検証しない。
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
 * @brief ui_geometry内部状態管理構造体
 *
 */
struct ui_geometry {
    // size_t vertex_count;        /**< ui_geometryが所有する頂点数(当面は1矩形領域のみなので、三角形2枚分で頂点数は4固定) */
    // ui_vertex_t* vertices;      /**< ui_geometryが所有する頂点配列 */

    // size_t index_count;
    // uint16_t* indices;
    gpu_buffer_range_t vbo_range;
    gpu_buffer_range_t ebo_range;
};

// ============================================================
// Public API
// ============================================================

geometry_result_t ui_geometry_create_from_indexed_data(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, size_t vertex_count_, const ui_vertex_t* vertices_, size_t index_count_, const uint16_t* indices_, ui_geometry_t** out_geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    ui_geometry_t* tmp_geometry = NULL;

    size_t vertex_upload_size = 0;
    range_allocation_t vbo_alloc_info = { 0 };
    gpu_buffer_range_t vbo_range = { 0 };
    bool vbo_written = false;

    size_t index_upload_size = 0;
    range_allocation_t ebo_alloc_info = { 0 };
    gpu_buffer_range_t ebo_range = { 0 };
    bool ebo_written = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(indices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_geometry_, ret, GEOMETRY_BAD_OPERATION);
    if(4 != vertex_count_ || 6 != index_count_) {
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - Provided vertex_count_ or index_count_ is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(vertex_count_, sizeof(ui_vertex_t), &vertex_upload_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - CPU-side vertex array size overflow. vertex_count = %zu, vertex_size = %zu.", geometry_result_to_str(ret), vertex_count_, sizeof(ui_vertex_t));
        goto cleanup;
    }
    if(!size_mul_checked(index_count_, sizeof(uint16_t), &index_upload_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - CPU-side index array size overflow. index_count = %zu, index_size = %zu.", geometry_result_to_str(ret), index_count_, sizeof(uint16_t));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
#if ENABLE_VALID_DEEP == 1
    for(size_t i = 0; i != index_count_; ++i) {
        if(indices_[i] >= vertex_count_) {
            ret = GEOMETRY_INVALID_ARGUMENT;
            ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - Index is out of vertex range.", geometry_result_to_str(ret));
            goto cleanup;
        }
    }
#endif
#endif

    // Prepare.
    // 一時リソース確保
    ret_general_allocator = general_allocator_allocate(sizeof(ui_geometry_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_geometry);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    // TODO: alignmentチェックをwriteに追加、引数にrequired_align_を追加する, なのでここではalignmentチェックは行わない
    ret_buffer_manager = gpu_buffer_manager_write(vbo_manager_, vertex_upload_size, vertices_, &vbo_alloc_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - Failed to import ui geometry. reason=vbo_write_failed, vertex_count=%zu", geometry_result_to_str(ret), vertex_count_);
        goto cleanup;
    }
    vbo_written = true;
    vbo_range.allocation_info = vbo_alloc_info;
    vbo_range.draw_range.first = vbo_alloc_info.offset / sizeof(ui_vertex_t);
    vbo_range.draw_range.count = vertex_count_;

    ret_buffer_manager = gpu_buffer_manager_write(ebo_manager_, index_upload_size, indices_, &ebo_alloc_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - Failed to import ui geometry. reason=ebo_write_failed, index_count=%zu", geometry_result_to_str(ret), index_count_);
        goto cleanup;
    }
    ebo_written = true;
    ebo_range.allocation_info = ebo_alloc_info;
    ebo_range.draw_range.first = ebo_alloc_info.offset / sizeof(uint16_t);
    ebo_range.draw_range.count = index_count_;

    tmp_geometry->vbo_range = vbo_range;
    tmp_geometry->ebo_range = ebo_range;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_geometry_is_valid(tmp_geometry)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - Result validation failed for 'tmp_geometry'.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_geometry_ = tmp_geometry;
    tmp_geometry = NULL;

    ret = GEOMETRY_SUCCESS;

cleanup:
    if(GEOMETRY_DATA_CORRUPTED == ret || GEOMETRY_SUCCESS == ret) {
        return ret;
    }
    if(ebo_written) {
        ret_buffer_manager = gpu_buffer_manager_free(ebo_manager_, &ebo_alloc_info);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = GEOMETRY_DATA_CORRUPTED;
            ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - EBO rollback failed.", geometry_result_to_str(ret));
            return ret;
        }
    }
    if(vbo_written) {
        ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &vbo_alloc_info);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = GEOMETRY_DATA_CORRUPTED;
            ERROR_MESSAGE("ui_geometry_create_from_indexed_data(%s) - VBO rollback failed.", geometry_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_geometry) {
        general_allocator_free((void**)&tmp_geometry, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    return ret;
}

geometry_result_t ui_geometry_destroy(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, ui_geometry_t** geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_geometry_is_valid(*geometry_)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_geometry_destroy(%s) - Provided geometry_ is corrupted.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &(*geometry_)->vbo_range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = geometry_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_destroy(%s) - gpu_buffer_manager_free failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    ret_buffer_manager = gpu_buffer_manager_free(ebo_manager_, &(*geometry_)->ebo_range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_geometry_destroy(%s) - gpu_buffer_manager_free failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    general_allocator_free((void**)geometry_, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

geometry_result_t ui_geometry_draw_range_get(const ui_geometry_t* geometry_, draw_range_t* out_vbo_range_, draw_range_t* out_ebo_range_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vbo_range_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_ebo_range_, ret, GEOMETRY_INVALID_ARGUMENT);

    *out_vbo_range_ = geometry_->vbo_range.draw_range;
    *out_ebo_range_ = geometry_->ebo_range.draw_range;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

bool ui_geometry_is_valid(const ui_geometry_t* geometry_) {
    if(NULL == geometry_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(geometry_)) {
        return false;
    }

    if(!gpu_buffer_range_is_valid(&geometry_->vbo_range) || !gpu_buffer_range_is_valid(&geometry_->ebo_range)) {
        return false;
    }

    const draw_range_t* vbo_range = &geometry_->vbo_range.draw_range;
    const range_allocation_t* vbo_allocation_info = &geometry_->vbo_range.allocation_info;
    if(0 != (vbo_allocation_info->offset % sizeof(ui_vertex_t))) {
        return false;
    }
    if(vbo_range->first != (vbo_allocation_info->offset / sizeof(ui_vertex_t))) {
        return false;
    }
    if(vbo_range->count > (vbo_allocation_info->allocated_size / sizeof(ui_vertex_t))) {
        return false;
    }

    const draw_range_t* ebo_range = &geometry_->ebo_range.draw_range;
    const range_allocation_t* ebo_allocation_info = &geometry_->ebo_range.allocation_info;
    if(0 != (ebo_allocation_info->offset % sizeof(uint16_t))) {
        return false;
    }
    if(ebo_range->first != (ebo_allocation_info->offset / sizeof(uint16_t))) {
        return false;
    }
    if(ebo_range->count > (ebo_allocation_info->allocated_size / sizeof(uint16_t))) {
        return false;
    }

    if(4 != vbo_range->count || 6 != ebo_range->count) {
        return false;
    }

    return true;
}
