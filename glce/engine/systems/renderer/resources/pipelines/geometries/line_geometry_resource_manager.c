// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/pipelines/geometries/line_geometry_resource_manager.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/core/geometry_primitive/aabb_3d.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/line_geometry.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"
#include "engine/systems/renderer/resources/registries/geometries/line_geometry_registry.h"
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
 * - CPU Geometryの生成はLine Geometry Moduleへ委譲する。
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
 *   Line Geometry Moduleへ委譲する。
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

struct line_geometry_resource_manager {
    line_geometry_registry_t* registry;
    gpu_buffer_manager_t* vbo_manager;
};

resource_pipeline_result_t line_geometry_resource_manager_create(const line_geometry_resource_manager_config_t* config_, renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, line_geometry_resource_manager_t** out_resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    line_geometry_resource_manager_t* tmp_resource_manager = NULL;

    gpu_buffer_manager_config_t gpu_buffer_manager_config = { 0 };
    subsystem_allocator_rollback_point_t rollback_point = { 0 };
    size_t gpu_buffer_size = 0;
    bool rollback_point_created = false;

    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_resource_manager_, ret, RESOURCE_PIPELINE_BAD_OPERATION);
    if(0 == config_->line_capacity || 0 == config_->max_allocation_count || 0 == config_->max_geometry_count) {
        ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;
        ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - Provided config_ is not valid.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_subsystem_allocator = subsystem_allocator_rollback_point_get(allocator_, &rollback_point);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_pipeline_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - subsystem_allocator_rollback_point_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    rollback_point_created = true;

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(line_geometry_resource_manager_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_resource_manager);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_pipeline_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - subsystem_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    // GPU Buffer Manager.
    if(!size_mul_checked(config_->line_capacity, sizeof(line_vertex_t) * 2, &gpu_buffer_size)) {
        ret = RESOURCE_PIPELINE_OVERFLOW;
        ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - Line Geometry VBO overflow.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    gpu_buffer_manager_config.base_align = sizeof(line_vertex_t);
    gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    gpu_buffer_manager_config.max_allocation_count = config_->max_allocation_count;
    gpu_buffer_manager_config.gpu_buffer_size = gpu_buffer_size;
    ret_buffer_manager = gpu_buffer_manager_create(backend_context_, &gpu_buffer_manager_config, &tmp_resource_manager->vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - gpu_buffer_manager_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    // Line Geometry Registry.
    ret_resource_registry = line_geometry_registry_create(config_->max_geometry_count, allocator_, &tmp_resource_manager->registry);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - line_geometry_registry_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!line_geometry_resource_manager_is_valid(tmp_resource_manager)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - Result validation failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_resource_manager_ = tmp_resource_manager;
    tmp_resource_manager = NULL;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_resource_manager && NULL != tmp_resource_manager->registry) {
        ret_resource_registry = line_geometry_registry_deinitialize(tmp_resource_manager->registry, tmp_resource_manager->vbo_manager);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - line_geometry_registry_deinitialize failed.", resource_pipeline_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_resource_manager && NULL != tmp_resource_manager->vbo_manager) {
        gpu_buffer_manager_destroy(&tmp_resource_manager->vbo_manager);
    }
    if(rollback_point_created) {
        ret_subsystem_allocator = subsystem_allocator_rollback(allocator_, &rollback_point);
        if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("line_geometry_resource_manager_create(%s) - subsystem_allocator rollback failed.", resource_pipeline_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_deinitialize(line_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!line_geometry_resource_manager_is_valid(resource_manager_)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("line_geometry_resource_manager_deinitialize(%s) - Precondition validation failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_registry = line_geometry_registry_deinitialize(resource_manager_->registry, resource_manager_->vbo_manager);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("line_geometry_resource_manager_deinitialize(%s) - line_geometry_registry_deinitialize failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    resource_manager_->registry = NULL;

    gpu_buffer_manager_destroy(&resource_manager_->vbo_manager);

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_resource_import(line_geometry_resource_manager_t* resource_manager_, const char* resource_name_, const line_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;

    line_geometry_t* geometry = NULL;
    bool exists = false;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_geometry_registry_exists(resource_manager_->registry, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_resource_import(%s) - line_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret = RESOURCE_PIPELINE_BAD_OPERATION;
        ERROR_MESSAGE("line_geometry_resource_manager_resource_import(%s) - Provided resource_name_ is already registered.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    ret_geometry = line_geometry_create_from_vertices(resource_manager_->vbo_manager, vertex_count_, vertices_, create_aabb_, &geometry);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = resource_pipeline_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("line_geometry_resource_manager_resource_import(%s) - Failed to create line geometry. reason=geometry_create_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
        goto cleanup;
    }

    // Geometry Registryへ登録
    ret_resource_registry = line_geometry_registry_register(resource_manager_->registry, resource_name_, &geometry, &tmp_geometry_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_resource_import(%s) - Failed to create line geometry. reason=geometry_register_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
        goto cleanup;
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != geometry) {
        ret_geometry = line_geometry_destroy(resource_manager_->vbo_manager, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("line_geometry_resource_manager_resource_import(%s) - line_geometry_destroy failed.", resource_pipeline_result_to_str(ret));
        }
    }
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_resource_acquire(line_geometry_resource_manager_t* resource_manager_, const char* resource_name_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_geometry_registry_acquire(resource_manager_->registry, resource_name_, &tmp_geometry_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_resource_acquire(%s) - line_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_resource_release(line_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_geometry_registry_release(resource_manager_->registry, resource_manager_->vbo_manager, geometry_id_);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_resource_release(%s) - line_geometry_registry_release failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_resource_exists(line_geometry_resource_manager_t* resource_manager_, const char* resource_name_, bool* out_exists_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_geometry_registry_exists(resource_manager_->registry, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_resource_exists(%s) - line_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_exists_ = exists;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_draw_range_get(line_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, draw_range_t* out_draw_range_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    draw_range_t tmp_draw_range = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_draw_range_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_geometry_registry_draw_range_get(resource_manager_->registry, geometry_id_, &tmp_draw_range);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_draw_range_get(%s) - line_geometry_registry_draw_range_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_draw_range_ = tmp_draw_range;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_local_aabb_get(line_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, aabb_3d_t* out_aabb_3d_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    aabb_3d_t tmp_aabb_3d = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_3d_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = line_geometry_registry_local_aabb_get(resource_manager_->registry, geometry_id_, &tmp_aabb_3d);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_local_aabb_get(%s) - line_geometry_registry_local_aabb_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_3d_ = tmp_aabb_3d;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_resource_name_get(line_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, const char** out_resource_name_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    const char* tmp_resource_name = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_resource_name_, ret, RESOURCE_PIPELINE_BAD_OPERATION);

    ret_resource_registry = line_geometry_registry_resource_name_get(resource_manager_->registry, geometry_id_, &tmp_resource_name);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("line_geometry_resource_manager_resource_name_get(%s) - line_geometry_registry_resource_name_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_resource_name_ = tmp_resource_name;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_vbo_bind(line_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_bind(resource_manager_->vbo_manager, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("line_geometry_resource_manager_vbo_bind(%s) - gpu_buffer_manager_bind failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t line_geometry_resource_manager_vbo_unbind(line_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_unbind(resource_manager_->vbo_manager, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("line_geometry_resource_manager_vbo_unbind(%s) - gpu_buffer_manager_unbind failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

void line_geometry_resource_manager_vbo_status_get(const line_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_) {
    if(NULL == resource_manager_ || NULL == out_status_) {
        return;
    }

    gpu_buffer_manager_status_get(resource_manager_->vbo_manager, out_status_);
}

bool line_geometry_resource_manager_is_valid(const line_geometry_resource_manager_t* resource_manager_) {
    if(NULL == resource_manager_) {
        return false;
    }
    if(!gpu_buffer_manager_is_valid(resource_manager_->vbo_manager)) {
        return false;
    }
    if(!line_geometry_registry_is_valid(resource_manager_->registry)) {
        return false;
    }
    return true;
}
