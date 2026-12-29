// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/point_mesh_resource_operation.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/core/geometry_primitive/aabb_3d.h"
#include "engine/core/geometry_primitive/vertex.h"

#include "engine/containers/choco_string.h"

#include "engine/systems/renderer/resources/geometries/conversion/geometry_conversion.h"
#include "engine/systems/renderer/resources/geometries/dynamic_point_geometry.h"

#include "engine/systems/renderer/resources/meshes/static_point_mesh.h"
#include "engine/systems/renderer/resources/meshes/dynamic_point_mesh.h"
#include "engine/systems/renderer/resources/meshes/line_mesh.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/static_point_geometry_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/static_point_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/geometries/static_point_geometry_resource_manager.h"
#include "engine/systems/renderer/resources/pipelines/geometries/line_geometry_resource_manager.h"

#include "engine/systems/renderer/renderer_frontend/internal/renderer_frontend_internal.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_err_utils.h"

static renderer_frontend_result_t static_point_geometry_import_or_acquire(static_point_geometry_resource_manager_t* resource_manager_, const static_point_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_);

renderer_frontend_result_t renderer_frontend_static_point_mesh_import_or_acquire(renderer_frontend_t* renderer_frontend_, const static_point_geometry_import_config_t* geometry_config_, static_point_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    static_point_mesh_t tmp_mesh = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret = static_point_geometry_import_or_acquire(renderer_frontend_->static_point_geometry_resource_manager, geometry_config_, &tmp_mesh.geometry_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_import_or_acquire(%s) - static_point_geometry_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_point_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* resource_name_, static_point_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = static_point_geometry_resource_manager_resource_acquire(renderer_frontend_->static_point_geometry_resource_manager, resource_name_, &tmp_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_acquire(%s) - static_point_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    out_mesh_->geometry_id = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_point_mesh_release(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = static_point_geometry_resource_manager_resource_release(renderer_frontend_->static_point_geometry_resource_manager, mesh_->geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_release(%s) - static_point_geometry_resource_manager_resource_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_static_point_mesh_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* mesh_, aabb_3d_t* out_aabb_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    aabb_3d_t tmp_aabb = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = static_point_geometry_resource_manager_local_aabb_get(renderer_frontend_->static_point_geometry_resource_manager, mesh_->geometry_id, &tmp_aabb);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_local_aabb_get(%s) - static_point_geometry_resource_manager_local_aabb_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_ = tmp_aabb;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

// NOTE: 初回import時に指定した色のAABB Meshを取得する(再import時に別の色を指定した場合は無視される)
renderer_frontend_result_t renderer_frontend_static_point_mesh_aabb_mesh_create(renderer_frontend_t* renderer_frontend_, const static_point_mesh_t* src_mesh_, vec4u8_t color_, line_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;
    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;

    aabb_3d_t local_aabb = { 0 };
    choco_string_t* aabb_resource_name = NULL;
    const char* geometry_resource_name = NULL;
    line_vertex_t aabb_vertices[AABB_LINE_VERTEX_COUNT] = { 0 };
    line_mesh_t debug_aabb_mesh = { 0 };
    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(src_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    // Debug AABB Resource Name.
    ret_resource_pipeline = static_point_geometry_resource_manager_resource_name_get(renderer_frontend_->static_point_geometry_resource_manager, src_mesh_->geometry_id, &geometry_resource_name);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_aabb_mesh_create(%s) - static_point_geometry_resource_manager_resource_name_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_create_from_c_string(geometry_resource_name, &aabb_resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = renderer_frontend_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_aabb_mesh_create(%s) - choco_string_create_from_c_string failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_concat_from_c_string("_static_point_debug_aabb", aabb_resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = renderer_frontend_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_aabb_mesh_create(%s) - choco_string_concat_from_c_string failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Acquire or import debug AABB geometry.
    ret_resource_pipeline = line_geometry_resource_manager_resource_exists(renderer_frontend_->line_geometry_resource_manager, choco_string_c_str(aabb_resource_name), &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_static_point_mesh_aabb_mesh_create(%s) - line_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_pipeline = line_geometry_resource_manager_resource_acquire(renderer_frontend_->line_geometry_resource_manager, choco_string_c_str(aabb_resource_name), &debug_aabb_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("renderer_frontend_static_point_mesh_aabb_mesh_create(%s) - line_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_resource_pipeline = static_point_geometry_resource_manager_local_aabb_get(renderer_frontend_->static_point_geometry_resource_manager, src_mesh_->geometry_id, &local_aabb);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("renderer_frontend_static_point_mesh_aabb_mesh_create(%s) - static_point_geometry_resource_manager_local_aabb_get failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_geometry = geometry_conversion_aabb_3d_to_line_vertices(&local_aabb, color_, aabb_vertices);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = renderer_frontend_result_convert_geometry(ret_geometry);
            ERROR_MESSAGE("renderer_frontend_static_point_mesh_aabb_mesh_create(%s) - geometry_conversion_aabb_3d_to_line_vertices failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_resource_pipeline = line_geometry_resource_manager_resource_import(renderer_frontend_->line_geometry_resource_manager, choco_string_c_str(aabb_resource_name), aabb_vertices, AABB_LINE_VERTEX_COUNT, false, &debug_aabb_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("renderer_frontend_static_point_mesh_aabb_mesh_create(%s) - line_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    choco_string_destroy(&aabb_resource_name);

    *out_mesh_ = debug_aabb_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    choco_string_destroy(&aabb_resource_name);

    return ret;
}

// out_local_aabb_ != NULLの場合はaabbを生成し、格納する
renderer_frontend_result_t renderer_frontend_dynamic_point_mesh_create_from_vertices(renderer_frontend_t* renderer_frontend_, const point_vertex_t* vertices_, size_t vertex_count_, dynamic_point_mesh_t* out_mesh_, aabb_3d_t* out_local_aabb_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;

    dynamic_point_geometry_t* tmp_geometry = NULL;
    draw_range_t draw_range = { 0 };
    aabb_3d_t aabb = { 0 };
    const bool create_aabb = (NULL != out_local_aabb_) ? true : false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if(0 == vertex_count_) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_create_from_vertices(%s) - Provided vertex_count_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_geometry = dynamic_point_geometry_create_from_vertices(renderer_frontend_->dynamic_point_vbo_manager, vertex_count_, vertices_, create_aabb, &tmp_geometry);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_create_from_vertices(%s) - dynamic_point_geometry_create_from_vertices failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_geometry = dynamic_point_geometry_draw_range_get(tmp_geometry, &draw_range);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_create_from_vertices(%s) - dynamic_point_geometry_draw_range_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    if(create_aabb) {
        ret_geometry = dynamic_point_geometry_local_aabb_get(tmp_geometry, &aabb);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = renderer_frontend_result_convert_geometry(ret_geometry);
            ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_create_from_vertices(%s) - dynamic_point_geometry_local_aabb_get failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    ret_geometry = dynamic_point_geometry_destroy(&tmp_geometry);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_create_from_vertices(%s) - dynamic_point_geometry_destroy failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    out_mesh_->range = draw_range;
    if(create_aabb) {
        *out_local_aabb_ = aabb;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_geometry) {
        ret_geometry = dynamic_point_geometry_destroy(&tmp_geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_dynamic_point_mesh_create_from_vertices(%s) - Roll back failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }
    return ret;
}

static renderer_frontend_result_t static_point_geometry_import_or_acquire(static_point_geometry_resource_manager_t* resource_manager_, const static_point_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!static_point_geometry_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("static_point_geometry_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_pipeline = static_point_geometry_resource_manager_resource_exists(resource_manager_, choco_string_c_str(import_config_->resource_name), &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("static_point_geometry_import_or_acquire(%s) - static_point_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_pipeline = static_point_geometry_resource_manager_resource_acquire(resource_manager_, choco_string_c_str(import_config_->resource_name), &tmp_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("static_point_geometry_import_or_acquire(%s) - static_point_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_VERTICES == import_config_->source_type) {
            ret_resource_pipeline = static_point_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), import_config_->source.vertices.vertices, import_config_->source.vertices.vertex_count, import_config_->create_aabb, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("static_point_geometry_import_or_acquire(%s) - static_point_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("static_point_geometry_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}
