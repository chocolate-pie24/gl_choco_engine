// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/pipelines/geometries/untextured_mesh_geometry_pipeline.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"
#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/stl_ascii_loader.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/untextured_mesh_geometry.h"
#include "engine/systems/renderer/resources/shaders/core/shader_resource_types.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"
#include "engine/systems/renderer/resources/registries/geometries/untextured_mesh_geometry_registry.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_err_utils.h"

resource_pipeline_result_t untextured_mesh_geometry_pipeline_import_from_file(gpu_buffer_manager_t* vbo_manager_, untextured_mesh_geometry_registry_t* geometry_registry_, const char* resource_name_, const char* resource_fullpath_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;
    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    point_normal_vertex_t* vertices = NULL;
    size_t vertex_count = 0;
    size_t write_size = 0;
    uint16_t tmp_geometry_id = 0;
    vbo_range_t tmp_buffer_range = { 0 };
    bool vbo_written = false;
    bool exists = false;

    untextured_mesh_geometry_t* geometry = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_fullpath_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = untextured_mesh_geometry_registry_exists(geometry_registry_, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_file(%s) - untextured_mesh_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = untextured_mesh_geometry_registry_acquire(geometry_registry_, resource_name_, &tmp_geometry_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_file(%s) - untextured_mesh_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_loader = stl_ascii_loader_load(resource_fullpath_, &vertex_count, &vertices);
        if(LOADER_SUCCESS != ret_loader) {
            ret = resource_pipeline_result_convert_loader(ret_loader);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_file(%s) - Failed to import untextured mesh geometry. reason=stl_load_failed, geometry_name='%s'", resource_pipeline_result_to_str(ret), resource_name_);
            goto cleanup;
        }

        ret_geometry = untextured_mesh_geometry_create_from_vertices(vertex_count, vertices, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = resource_pipeline_result_convert_geometry(ret_geometry);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_file(%s) - Failed to import untextured mesh geometry. reason=geometry_create_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count);
            goto cleanup;
        }

        if(!size_mul_checked(vertex_count, sizeof(point_normal_vertex_t), &write_size)) {
            ret = RESOURCE_PIPELINE_OVERFLOW;
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_file(%s) - vbo write size overflow failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
        ret_buffer_manager = gpu_buffer_manager_write(vbo_manager_, write_size, vertices, &tmp_buffer_range.allocation_info);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_file(%s) - Failed to import untextured mesh geometry. reason=vbo_write_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count);
            goto cleanup;
        }
        vbo_written = true;
        // Renderer FrontendによってGPU Buffer Managerのbase_alignはsizeof(point_normal_vertex_t)に設定されている。
        // gpu_buffer_manager_write()の成功契約によりallocation offsetはsizeof(point_normal_vertex_t)の整数倍であることが保証されるため、
        // ここではalignmentの再検査を行わない。
        tmp_buffer_range.draw_range.first_vertex_count = tmp_buffer_range.allocation_info.offset / sizeof(point_normal_vertex_t);
        tmp_buffer_range.draw_range.vertex_count = vertex_count;

        stl_ascii_loader_vertices_destroy(&vertices);

        ret_resource_registry = untextured_mesh_geometry_registry_register(geometry_registry_, resource_name_, &geometry, &tmp_buffer_range, &tmp_geometry_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_file(%s) - Failed to import untextured mesh geometry. reason=geometry_register_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count);
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret) {
        return ret;
    }
    if(RESOURCE_PIPELINE_SUCCESS != ret && vbo_written) {
        ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &tmp_buffer_range.allocation_info);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_file(%s) - VBO rollback failed.", resource_pipeline_result_to_str(ret));
            return ret;
        }
    }
    untextured_mesh_geometry_destroy(&geometry);
    if(NULL != vertices) {
        stl_ascii_loader_vertices_destroy(&vertices);
    }

    return ret;
}

resource_pipeline_result_t untextured_mesh_geometry_pipeline_import_from_vertices(gpu_buffer_manager_t* vbo_manager_, untextured_mesh_geometry_registry_t* geometry_registry_, const char* resource_name_, const point_normal_vertex_t* vertices_, size_t vertex_count_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;
    vbo_range_t tmp_buffer_range = { 0 };
    size_t write_size = 0;
    bool exists = false;

    untextured_mesh_geometry_t* geometry = NULL;
    bool vbo_written = false;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = untextured_mesh_geometry_registry_exists(geometry_registry_, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_vertices(%s) - untextured_mesh_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = untextured_mesh_geometry_registry_acquire(geometry_registry_, resource_name_, &tmp_geometry_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_vertices(%s) - untextured_mesh_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_geometry = untextured_mesh_geometry_create_from_vertices(vertex_count_, vertices_, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = resource_pipeline_result_convert_geometry(ret_geometry);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_vertices(%s) - Failed to import untextured mesh geometry. reason=geometry_create_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
            goto cleanup;
        }

        if(!size_mul_checked(vertex_count_, sizeof(point_normal_vertex_t), &write_size)) {
            ret = RESOURCE_PIPELINE_OVERFLOW;
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_vertices(%s) - vbo write size overflow failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
        ret_buffer_manager = gpu_buffer_manager_write(vbo_manager_, write_size, vertices_, &tmp_buffer_range.allocation_info);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_vertices(%s) - Failed to import untextured mesh geometry. reason=vbo_write_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
            goto cleanup;
        }
        vbo_written = true;
        // Renderer FrontendによってGPU Buffer Managerのbase_alignはsizeof(point_normal_vertex_t)に設定されている。
        // gpu_buffer_manager_write()の成功契約によりallocation offsetはsizeof(point_normal_vertex_t)の整数倍であることが保証されるため、
        // ここではalignmentの再検査を行わない。
        tmp_buffer_range.draw_range.first_vertex_count = tmp_buffer_range.allocation_info.offset / sizeof(point_normal_vertex_t);
        tmp_buffer_range.draw_range.vertex_count = vertex_count_;

        // Geometry Registryへ登録
        ret_resource_registry = untextured_mesh_geometry_registry_register(geometry_registry_, resource_name_, &geometry, &tmp_buffer_range, &tmp_geometry_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_vertices(%s) - Failed to import untextured mesh geometry. reason=geometry_register_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret) {
        return ret;
    }
    if(RESOURCE_PIPELINE_SUCCESS != ret && vbo_written) {
        ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &tmp_buffer_range.allocation_info);
        if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("untextured_mesh_geometry_pipeline_import_from_vertices(%s) - VBO rollback failed.", resource_pipeline_result_to_str(ret));
            return ret;
        }
    }
    untextured_mesh_geometry_destroy(&geometry);
    return ret;
}

/*
 * API-specific Validation Policy
 *
 * Preconditions:
 * - vbo_manager_とgeometry_registry_のNULLを
 *   全Build Modeで検査する。
 * - Geometry IDの範囲、対象EntryのRegistered State、
 *   およびRegistryのcanonical validityは、
 *   untextured_mesh_geometry_registry_release()へ委譲する。
 * - GPU Buffer Managerの内部整合性とAllocationの解放条件は、
 *   Registryを経由してGPU Buffer Manager自身のAPIに委譲する。
 * - Pipeline側ではこれらのValidationを重複して実行しない。
 *
 * Commit:
 * - Geometry Registryのrelease()を呼び出し、
 *   指定Geometryの利用権を1つ返却する。
 * - Reference Countが2以上の場合、RegistryはCountを
 *   1減少させ、Resourceの登録状態を維持する。
 * - Reference Countが1の場合、Registryは対応する
 *   VBO AllocationとCPU Geometryを解放し、
 *   対象EntryをEmpty Stateへ戻す。
 * - 本PipelineはReference CountやEntryを直接変更しない。
 *
 * Result:
 * - Registryのrelease()が返したResultを
 *   Resource PipelineのResult Codeへ変換する。
 * - Registryのrelease()が成功した場合は
 *   RESOURCE_PIPELINE_SUCCESSを返す。
 * - 下位Operationの失敗は変換後のResult Codeとして返す。
 *
 * Postconditions:
 * - Registryのstable state成立はRegistry側の
 *   release() contractに委譲する。
 * - Pipeline側ではCommit後のcanonical validationを
 *   重複して実行しない。
 *
 * Failure:
 * - Pipeline自身によるResourceの確保やOwnership Transferは
 *   発生しないため、独立したrollback処理を持たない。
 * - Commit前の引数不正ではResourceを変更しない。
 * - 下位RegistryがDATA_CORRUPTEDを返した場合、
 *   Resourceの解放完了および内部状態の復元を保証しない。
 */
resource_pipeline_result_t untextured_mesh_geometry_pipeline_release(gpu_buffer_manager_t* vbo_manager_, untextured_mesh_geometry_registry_t* geometry_registry_, uint16_t geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = untextured_mesh_geometry_registry_release(geometry_registry_, vbo_manager_, geometry_id_);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("untextured_mesh_geometry_pipeline_release(%s) - untextured_mesh_geometry_registry_release failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}
