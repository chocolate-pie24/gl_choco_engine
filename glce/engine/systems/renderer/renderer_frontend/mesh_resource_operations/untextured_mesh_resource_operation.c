// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/untextured_mesh_resource_operation.h"

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/core/geometry_primitive/aabb_3d.h"

#include "engine/containers/choco_string.h"

#include "engine/systems/renderer/resources/geometries/conversion/geometry_conversion.h"

#include "engine/systems/renderer/resources/materials/material_types.h"
#include "engine/systems/renderer/resources/meshes/untextured_mesh.h"
#include "engine/systems/renderer/resources/meshes/line_mesh.h"

#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/phong_material_config_loader.h"
#include "engine/systems/renderer/resources/loaders/stl_ascii_loader.h"

#include "engine/systems/renderer/resources/registries/materials/phong_material_registry.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/phong_material_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/point_normal_geometry_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/phong_material_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/point_normal_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/geometries/point_normal_geometry_resource_manager.h"
#include "engine/systems/renderer/resources/pipelines/geometries/line_geometry_resource_manager.h"

#include "engine/systems/renderer/renderer_frontend/internal/renderer_frontend_internal.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_err_utils.h"

static renderer_frontend_result_t point_normal_geometry_import_or_acquire(point_normal_geometry_resource_manager_t* resource_manager_, const point_normal_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_);
static renderer_frontend_result_t phong_material_import_or_acquire(phong_material_registry_t* registry_, const phong_material_import_config_t* import_config_, uint16_t* out_material_id_);

renderer_frontend_result_t renderer_frontend_untextured_mesh_import_or_acquire(renderer_frontend_t* renderer_frontend_, const point_normal_geometry_import_config_t* geometry_config_, const phong_material_import_config_t* material_config_, untextured_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    untextured_mesh_t tmp_mesh = { 0 };
    bool geometry_acquired = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(material_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret = point_normal_geometry_import_or_acquire(renderer_frontend_->point_normal_geometry_resource_manager, geometry_config_, &tmp_mesh.geometry_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_import_or_acquire(%s) - point_normal_geometry_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_acquired = true;

    ret = phong_material_import_or_acquire(renderer_frontend_->phong_material_registry, material_config_, &tmp_mesh.material_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_import_or_acquire(%s) - phong_material_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(geometry_acquired) {
        ret_resource_pipeline = point_normal_geometry_resource_manager_resource_release(renderer_frontend_->point_normal_geometry_resource_manager, tmp_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_untextured_mesh_import_or_acquire(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
        }
    }

    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* geometry_resource_name_, const char* material_resource_name_, untextured_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    untextured_mesh_t tmp_mesh = { 0 };
    bool geometry_acquired = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(material_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_acquire(renderer_frontend_->point_normal_geometry_resource_manager, geometry_resource_name_, &tmp_mesh.geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_acquire(%s) - point_normal_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_acquired = true;

    ret_resource_registry = phong_material_registry_acquire(renderer_frontend_->phong_material_registry, material_resource_name_, &tmp_mesh.material_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_acquire(%s) - phong_material_registry_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(geometry_acquired) {
        ret_resource_pipeline = point_normal_geometry_resource_manager_resource_release(renderer_frontend_->point_normal_geometry_resource_manager, tmp_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_untextured_mesh_acquire(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
        }
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_release(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool geometry_exists = false;
    bool material_exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    // Preflight.
    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_exists_by_id(renderer_frontend_->point_normal_geometry_resource_manager, mesh_->geometry_id, &geometry_exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - point_normal_geometry_resource_manager_resource_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_registry = phong_material_registry_exists_by_id(renderer_frontend_->phong_material_registry, mesh_->material_id, &material_exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - phong_material_registry_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!geometry_exists || !material_exists) {
        ret = RENDERER_FRONTEND_BAD_OPERATION;
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - Provided mesh_ is not registered.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_release(renderer_frontend_->point_normal_geometry_resource_manager, mesh_->geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED; // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - point_normal_geometry_resource_manager_resource_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = phong_material_registry_release(renderer_frontend_->phong_material_registry, mesh_->material_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;  // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_release(%s) - phong_material_registry_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* mesh_, aabb_3d_t* out_aabb_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    aabb_3d_t tmp_aabb = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = point_normal_geometry_resource_manager_local_aabb_get(renderer_frontend_->point_normal_geometry_resource_manager, mesh_->geometry_id, &tmp_aabb);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_local_aabb_get(%s) - point_normal_geometry_resource_manager_local_aabb_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_ = tmp_aabb;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_untextured_mesh_aabb_mesh_create(renderer_frontend_t* renderer_frontend_, const untextured_mesh_t* src_mesh_, vec4u8_t color_, line_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;
    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;

    aabb_3d_t local_aabb = { 0 };
    choco_string_t* aabb_resource_name = NULL;
    const char* geometry_resource_name = NULL;
    line_vertex_t aabb_vertices[AABB_LINE_VERTEX_COUNT] = { 0 };
    line_mesh_t debug_aabb_mesh = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(src_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    // Debug AABB Resource Name.
    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_name_get(renderer_frontend_->point_normal_geometry_resource_manager, src_mesh_->geometry_id, &geometry_resource_name);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_aabb_mesh_create(%s) - point_normal_geometry_resource_manager_resource_name_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_create_from_c_string(geometry_resource_name, &aabb_resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = renderer_frontend_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_aabb_mesh_create(%s) - choco_string_create_from_c_string failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_concat_from_c_string("_untextured_debug_aabb", aabb_resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = renderer_frontend_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_aabb_mesh_create(%s) - choco_string_concat_from_c_string failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Local AABB.
    ret_resource_pipeline = point_normal_geometry_resource_manager_local_aabb_get(renderer_frontend_->point_normal_geometry_resource_manager, src_mesh_->geometry_id, &local_aabb);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_aabb_mesh_create(%s) - point_normal_geometry_resource_manager_local_aabb_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_geometry = geometry_conversion_aabb_3d_to_line_vertices(&local_aabb, color_, aabb_vertices);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_aabb_mesh_create(%s) - geometry_conversion_aabb_3d_to_line_vertices failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_pipeline = line_geometry_resource_manager_resource_import(renderer_frontend_->line_geometry_resource_manager, choco_string_c_str(aabb_resource_name), aabb_vertices, AABB_LINE_VERTEX_COUNT, false, &debug_aabb_mesh.geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_untextured_mesh_aabb_mesh_create(%s) - line_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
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

static renderer_frontend_result_t point_normal_geometry_import_or_acquire(point_normal_geometry_resource_manager_t* resource_manager_, const point_normal_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    size_t tmp_vertex_count = 0;
    point_normal_vertex_t* tmp_vertices = NULL;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_pipeline = point_normal_geometry_resource_manager_resource_exists(resource_manager_, choco_string_c_str(import_config_->resource_name), &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - point_normal_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_pipeline = point_normal_geometry_resource_manager_resource_acquire(resource_manager_, choco_string_c_str(import_config_->resource_name), &tmp_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - point_normal_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_VERTICES == import_config_->source_type) {
            ret_resource_pipeline = point_normal_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), import_config_->source.vertices.vertices, import_config_->source.vertices.vertex_count, import_config_->create_aabb, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - point_normal_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        } else if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            ret_loader = stl_ascii_loader_load(choco_string_c_str(import_config_->source.file.file_fullpath), &tmp_vertex_count, &tmp_vertices);
            if(LOADER_SUCCESS != ret_loader) {
                ret = renderer_frontend_result_convert_loader(ret_loader);
                ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - stl_ascii_loader_load failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            ret_resource_pipeline = point_normal_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), tmp_vertices, tmp_vertex_count, import_config_->create_aabb, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - point_normal_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            stl_ascii_loader_vertices_destroy(&tmp_vertices);
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("point_normal_geometry_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_vertices) {
        stl_ascii_loader_vertices_destroy(&tmp_vertices);
    }
    return ret;
}

static renderer_frontend_result_t phong_material_import_or_acquire(phong_material_registry_t* registry_, const phong_material_import_config_t* import_config_, uint16_t* out_material_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;

    phong_material_config_t material_config = { 0 };
    phong_material_t material = { 0 };

    bool exists = false;
    uint16_t tmp_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_material_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!phong_material_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("phong_material_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_registry = phong_material_registry_exists(registry_, choco_string_c_str(import_config_->resource_name), &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("phong_material_import_or_acquire(%s) - phong_material_registry_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = phong_material_registry_acquire(registry_, choco_string_c_str(import_config_->resource_name), &tmp_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("phong_material_import_or_acquire(%s) - phong_material_registry_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            // TODO: phong_material_loader_loadへの変更を検討する
            ret_loader = phong_material_config_loader_load(choco_string_c_str(import_config_->source.file.file_fullpath), &material_config);
            if(LOADER_SUCCESS != ret_loader) {
                ret = renderer_frontend_result_convert_loader(ret_loader);
                ERROR_MESSAGE("phong_material_import_or_acquire(%s) - phong_material_config_loader_load failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            material.ambient = material_config.ambient;
            material.diffuse = material_config.diffuse;
            material.specular = material_config.specular;
            material.shininess = material_config.shininess;
        } else if(RESOURCE_IMPORT_SOURCE_MATERIAL == import_config_->source_type) {
            material = import_config_->source.material.material;
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("phong_material_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_resource_registry = phong_material_registry_register(registry_, choco_string_c_str(import_config_->resource_name), &material, &tmp_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("phong_material_import_or_acquire(%s) - phong_material_registry_register failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_material_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}
