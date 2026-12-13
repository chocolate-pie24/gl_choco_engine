// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/pipelines/geometries/line_mesh_geometry_pipeline.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"
#include "engine/base/linmath.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/line_mesh_geometry.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"
#include "engine/systems/renderer/resources/registries/geometries/line_mesh_geometry_registry.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_err_utils.h"

/*
 * Module Internal Contract
 *
 * Module State:
 * - 本Moduleは永続的な内部状態を保持しない。
 * - GPU Buffer ManagerとGeometry Registryはcallerからborrowする。
 * - Resourceの生成、転送、登録、解放を一連のOperationとして調整する。
 *
 * Resource Construction:
 * - CPU Geometryの生成はLine Mesh Geometry Moduleへ委譲する。
 * - 入力頂点配列またはAABBのOwnershipは取得しない。
 * - AABBから生成したCPU Geometryの頂点配列は、
 *   CPU GeometryからborrowしてVBOへ転送する。
 * - VBO Allocationの確保と頂点データの転送はGPU Buffer Managerへ委譲する。
 * - Resource Nameの複製と登録状態の管理は
 *   Geometry Registryへ委譲する。
 *
 * Temporary Ownership:
 * - CPU Geometry生成後、Registry登録までは
 *   本OperationがCPU Geometryを一時的に所有する。
 * - VBO書込成功後、Registry登録までは
 *   本OperationがVBO Allocationの解放責務を持つ。
 * - VBO書込成功状態はvbo_writtenによって管理する。
 * - Registry登録成功時、CPU GeometryとVBO Allocationの
 *   解放責務はGeometry Registryへ移転する。
 * - Registry登録成功後、本OperationはResourceを解放しない。
 *
 * Draw Range:
 * - VBO書込サイズはVertex CountとVertex Strideから計算する。
 * - size_mul_checked()によって書込サイズのoverflowを検査する。
 * - VBO Allocation Offsetはsizeof(line_vertex_t)の倍数である必要がある。
 * - first_vertex_countはAllocation Offsetをsizeof(line_vertex_t)で除算して求める。
 * - vertex_countにはCPU Geometryの頂点数を使用する。
 *
 * Commit:
 * - CPU GeometryとVBO Allocation Descriptorを
 *   Geometry Registryへ渡す。
 * - Registry登録成功がOwnership TransferのCommit境界となる。
 * - Registryは登録ResourceのReference Countを1に初期化する。
 * - Geometry IDは登録成功後にcallerへ出力する。
 *
 * Failure / Rollback:
 * - Commit前の回復可能な失敗では、
 *   確保済みVBO Allocationを先に解放する。
 * - VBO Allocationの解放成功後、CPU Geometryを破棄する。
 * - VBO Allocationのrollbackに失敗した場合は
 *   DATA_CORRUPTEDとして処理を中断する。
 * - DATA_CORRUPTEDの場合は通常のcleanupを行わない。
 * - 特にRegistry登録後の整合性異常では、
 *   Ownership Transferの完了状態を保証できないため、
 *   Pipeline側からResourceを解放しない。
 * - 回復可能な失敗ではGeometry IDの出力先を変更しない。
 *
 * Validation Responsibility:
 * - 頂点配列とAABBのsemantic validityは
 *   Line Mesh Geometry Moduleへ委譲する。
 * - VBO Allocationと書込条件の検証はGPU Buffer Managerへ委譲する。
 * - Resource Name、登録状態、Reference Countの検証は
 *   Geometry Registryへ委譲する。
 * - 本Moduleは書込サイズのoverflowと、
 *   Allocation Offset / Vertex Strideの整合性を検証する。
 * - 下位Moduleのcanonical validationを重複して実行しない。
 *
 * AI支援:
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */

resource_pipeline_result_t line_mesh_geometry_pipeline_import_from_vertices(gpu_buffer_manager_t* vbo_manager_, line_mesh_geometry_registry_t* geometry_registry_, const char* resource_name_, const line_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;

    line_mesh_geometry_t* geometry = NULL;
    bool exists = false;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_mesh_geometry_registry_exists(geometry_registry_, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_vertices(%s) - line_mesh_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = line_mesh_geometry_registry_acquire(geometry_registry_, resource_name_, &tmp_geometry_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_vertices(%s) - line_mesh_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_geometry = line_mesh_geometry_create_from_vertices(vbo_manager_, vertex_count_, vertices_, create_aabb_, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = resource_pipeline_result_convert_geometry(ret_geometry);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_vertices(%s) - Failed to import line mesh geometry. reason=geometry_create_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
            goto cleanup;
        }

        // Geometry Registryへ登録
        ret_resource_registry = line_mesh_geometry_registry_register(geometry_registry_, resource_name_, &geometry, &tmp_geometry_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_vertices(%s) - Failed to import line mesh geometry. reason=geometry_register_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != geometry) {
        ret_geometry = line_mesh_geometry_destroy(vbo_manager_, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = resource_pipeline_result_convert_geometry(ret_geometry);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_vertices(%s) - line_mesh_geometry_destroy failed.", resource_pipeline_result_to_str(ret));
        }
    }
    return ret;
}

resource_pipeline_result_t line_mesh_geometry_pipeline_import_from_aabb(gpu_buffer_manager_t* vbo_manager_, line_mesh_geometry_registry_t* geometry_registry_, const char* resource_name_, const aabb_3d_t* aabb_, vec4u8_t color_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    aabb_3d_result_t ret_aabb_3d = AABB_3D_INVALID_ARGUMENT;

    size_t vertex_count = 0;
    uint16_t tmp_geometry_id = 0;
    bool exists = false;

    vec3f_t aabb_vertices[8] = { 0 };
    line_vertex_t aabb_segment_vertices[24] = { 0 };

    line_mesh_geometry_t* geometry = NULL;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(aabb_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_mesh_geometry_registry_exists(geometry_registry_, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_aabb(%s) - line_mesh_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = line_mesh_geometry_registry_acquire(geometry_registry_, resource_name_, &tmp_geometry_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_aabb(%s) - line_mesh_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_aabb_3d = aabb_3d_vertices_get(aabb_, aabb_vertices);
        if(AABB_3D_SUCCESS != ret_aabb_3d) {
            ret = resource_pipeline_result_convert_aabb_3d(ret_aabb_3d);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_aabb(%s) - aabb_3d_vertices_get failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }

        aabb_segment_vertices[0].position = aabb_vertices[0];  aabb_segment_vertices[1].position = aabb_vertices[1]; // p0 - p1
        aabb_segment_vertices[2].position = aabb_vertices[1];  aabb_segment_vertices[3].position = aabb_vertices[2]; // p1 - p2
        aabb_segment_vertices[4].position = aabb_vertices[2];  aabb_segment_vertices[5].position = aabb_vertices[3]; // p2 - p3
        aabb_segment_vertices[6].position = aabb_vertices[3];  aabb_segment_vertices[7].position = aabb_vertices[0]; // p3 - p0

        aabb_segment_vertices[8].position = aabb_vertices[0];  aabb_segment_vertices[9].position = aabb_vertices[4]; // p0 - p4
        aabb_segment_vertices[10].position = aabb_vertices[1]; aabb_segment_vertices[11].position = aabb_vertices[5]; // p1 - p5
        aabb_segment_vertices[12].position = aabb_vertices[2]; aabb_segment_vertices[13].position = aabb_vertices[6]; // p2 - p6
        aabb_segment_vertices[14].position = aabb_vertices[3]; aabb_segment_vertices[15].position = aabb_vertices[7]; // p3 - p7

        aabb_segment_vertices[16].position = aabb_vertices[4]; aabb_segment_vertices[17].position = aabb_vertices[5]; // p4 - p5
        aabb_segment_vertices[18].position = aabb_vertices[5]; aabb_segment_vertices[19].position = aabb_vertices[6]; // p5 - p6
        aabb_segment_vertices[20].position = aabb_vertices[6]; aabb_segment_vertices[21].position = aabb_vertices[7]; // p6 - p7
        aabb_segment_vertices[22].position = aabb_vertices[7]; aabb_segment_vertices[23].position = aabb_vertices[4]; // p7 - p4
        for(size_t i = 0; i != 24; ++i) {
            aabb_segment_vertices[i].color = color_;
        }

        ret_geometry = line_mesh_geometry_create_from_vertices(vbo_manager_, 24, aabb_segment_vertices, false, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = resource_pipeline_result_convert_geometry(ret_geometry);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_aabb(%s) - Failed to import line mesh geometry. reason=geometry_create_failed, geometry_name='%s'", resource_pipeline_result_to_str(ret), resource_name_);
            goto cleanup;
        }

        ret_resource_registry = line_mesh_geometry_registry_register(geometry_registry_, resource_name_, &geometry, &tmp_geometry_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_aabb(%s) - Failed to import line mesh geometry. reason=geometry_register_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count);
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != geometry) {
        ret_geometry = line_mesh_geometry_destroy(vbo_manager_, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = resource_pipeline_result_convert_geometry(ret_geometry);
            ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_aabb(%s) - line_mesh_geometry_destroy failed.", resource_pipeline_result_to_str(ret));
        }
    }
    return ret;
}

resource_pipeline_result_t line_mesh_geometry_pipeline_acquire(line_mesh_geometry_registry_t* geometry_registry_, const char* resource_name_, uint16_t* out_geometry_id_)  {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_mesh_geometry_registry_acquire(geometry_registry_, resource_name_, &tmp_geometry_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_mesh_geometry_pipeline_import_from_vertices(%s) - line_mesh_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    return ret;
}

resource_pipeline_result_t line_mesh_geometry_pipeline_release(gpu_buffer_manager_t* vbo_manager_, line_mesh_geometry_registry_t* geometry_registry_, uint16_t geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_mesh_geometry_registry_release(geometry_registry_, vbo_manager_, geometry_id_);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_mesh_geometry_pipeline_release(%s) - line_mesh_geometry_pipeline_release failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}
