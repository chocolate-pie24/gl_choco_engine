// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/textured_mesh_resource_operation.h"

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/core/geometry_primitive/aabb_3d.h"

#include "engine/containers/choco_string.h"

#include "engine/io_utils/fs_path.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_texture_types.h"

#include "engine/systems/renderer/resources/geometries/conversion/geometry_conversion.h"

#include "engine/systems/renderer/resources/textures/texture_resource.h"

#include "engine/systems/renderer/resources/materials/material_types.h"
#include "engine/systems/renderer/resources/meshes/textured_mesh.h"
#include "engine/systems/renderer/resources/meshes/line_mesh.h"

#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/phong_material_config_loader.h"
#include "engine/systems/renderer/resources/loaders/bmp_loader.h"
#include "engine/systems/renderer/resources/loaders/tgeo_loader.h"
#include "engine/systems/renderer/resources/loaders/tmesh_config_loader.h"

#include "engine/systems/renderer/resources/registries/materials/phong_material_registry.h"
#include "engine/systems/renderer/resources/registries/texture/texture_registry.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/phong_material_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/textured_geometry_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/texture_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/phong_material_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/texture_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/textured_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/geometries/textured_geometry_resource_manager.h"
#include "engine/systems/renderer/resources/pipelines/geometries/line_geometry_resource_manager.h"

#include "engine/systems/renderer/renderer_frontend/internal/renderer_frontend_internal.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_err_utils.h"

static renderer_frontend_result_t tgeo_import(textured_geometry_resource_manager_t* resource_manager_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, bool create_aabb_, uint16_t* out_geometry_id_);
static renderer_frontend_result_t material_import(phong_material_registry_t* resource_registry_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, uint16_t* out_material_id_);
static renderer_frontend_result_t texture_import(renderer_backend_context_t* backend_context_, texture_registry_t* resource_registry_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, const char* builtin_texture_name_, uint16_t* out_texture_id_);

// TODO: ここから全て廃止
static renderer_frontend_result_t texture_import_or_acquire(const renderer_backend_context_t* backend_context_, texture_registry_t* registry_, const texture_import_config_t* import_config_, uint16_t* out_texture_id_);
static renderer_frontend_result_t textured_geometry_import_or_acquire_from_import_config(textured_geometry_resource_manager_t* resource_manager_, const textured_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_);
static renderer_frontend_result_t phong_material_import_or_acquire(phong_material_registry_t* registry_, const phong_material_import_config_t* import_config_, uint16_t* out_material_id_);
// TODO: ここまで全て廃止

renderer_frontend_result_t renderer_frontend_textured_mesh_import(renderer_frontend_t* renderer_frontend_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, bool create_aabb_, textured_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    fs_path_t* fs_path = NULL;
    tmesh_config_t mesh_config = { 0 };
    uint16_t tmp_geometry_id = 0;
    uint16_t tmp_material_id = 0;
    uint16_t tmp_diffuse_texture_id = 0;
    uint16_t tmp_specular_texture_id = 0;
    uint16_t tmp_normal_texture_id = 0;

    bool geometry_imported = false;
    bool material_imported = false;
    bool diffuse_texture_imported = false;
    bool specular_texture_imported = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(subdirectory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if('\0' == asset_root_path_[0]) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - Provided asset_root_path_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if('\0' == subdirectory_[0]) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - Provided subdirectory_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if('\0' == resource_name_[0]) {
        ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - Provided resource_name_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    ret_fs_path = fs_path_create(&fs_path, asset_root_path_, subdirectory_, resource_name_, "tmesh");
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_loader = tmesh_config_loader_load(fs_path_fullpath_get(fs_path), &mesh_config);
    if(LOADER_SUCCESS != ret_loader) {
        ret = renderer_frontend_result_convert_loader(ret_loader);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - tmesh_config_loader_load failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Resource import.
    ret = tgeo_import(renderer_frontend_->textured_geometry_resource_manager, asset_root_path_, mesh_config.geometry_subdirectory, mesh_config.geometry_resource_name, create_aabb_, &tmp_geometry_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - tgeo_import failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_imported = true;
    ret = material_import(renderer_frontend_->phong_material_registry, asset_root_path_, mesh_config.material_subdirectory, mesh_config.material_resource_name, &tmp_material_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - material_import failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    material_imported = true;
    // TODO: registryにbuiltin texture nameの取得APIを追加する
    ret = texture_import(renderer_frontend_->renderer_backend_context, renderer_frontend_->texture_registry, asset_root_path_, mesh_config.diffuse_subdirectory, mesh_config.diffuse_resource_name, "builtin.white", &tmp_diffuse_texture_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - texture_import(diffuse) failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    diffuse_texture_imported = true;
    ret = texture_import(renderer_frontend_->renderer_backend_context, renderer_frontend_->texture_registry, asset_root_path_, mesh_config.specular_subdirectory, mesh_config.specular_resource_name, "builtin.white", &tmp_specular_texture_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - texture_import(specular) failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    specular_texture_imported = true;
    ret = texture_import(renderer_frontend_->renderer_backend_context, renderer_frontend_->texture_registry, asset_root_path_, mesh_config.normal_subdirectory, mesh_config.normal_resource_name, "builtin.flat_normal", &tmp_normal_texture_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - texture_import(normal) failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Output.
    out_mesh_->geometry_id = tmp_geometry_id;
    out_mesh_->phong_material_id = tmp_material_id;
    out_mesh_->diffuse_texture_id = tmp_diffuse_texture_id;
    out_mesh_->normal_texture_id = tmp_normal_texture_id;
    out_mesh_->specular_texture_id = tmp_specular_texture_id;

    fs_path_destroy(&fs_path);

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != fs_path) {
        fs_path_destroy(&fs_path);
    }
    if(specular_texture_imported) {
        ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, tmp_specular_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - Specular texture rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(diffuse_texture_imported) {
        ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, tmp_diffuse_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - Diffuse texture rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(material_imported) {
        ret_resource_registry = phong_material_registry_release(renderer_frontend_->phong_material_registry, tmp_material_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - Material rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(geometry_imported) {
        ret_resource_pipeline = textured_geometry_resource_manager_resource_release(renderer_frontend_->textured_geometry_resource_manager, tmp_geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_import(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_textured_mesh_import_or_acquire(
    renderer_frontend_t* renderer_frontend_,
    const textured_geometry_import_config_t* geometry_config_,
    const phong_material_import_config_t* material_config_,
    const texture_import_config_t* diffuse_texture_config_,
    const texture_import_config_t* specular_texture_config_,
    const texture_import_config_t* normal_texture_config_,
    textured_mesh_t* out_mesh_) {

    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    textured_mesh_t tmp_mesh = { 0 };
    bool geometry_acquired = false;
    bool material_acquired = false;
    bool diffuse_texture_acquired = false;
    bool specular_texture_acquired = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(material_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(diffuse_texture_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(specular_texture_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(normal_texture_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret = textured_geometry_import_or_acquire_from_import_config(renderer_frontend_->textured_geometry_resource_manager, geometry_config_, &tmp_mesh.geometry_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - textured_geometry_import_or_acquire_from_import_config failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_acquired = true;

    ret = phong_material_import_or_acquire(renderer_frontend_->phong_material_registry, material_config_, &tmp_mesh.phong_material_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - phong_material_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    material_acquired = true;

    ret = texture_import_or_acquire(renderer_frontend_->renderer_backend_context, renderer_frontend_->texture_registry, diffuse_texture_config_, &tmp_mesh.diffuse_texture_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - texture_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    diffuse_texture_acquired = true;

    ret = texture_import_or_acquire(renderer_frontend_->renderer_backend_context, renderer_frontend_->texture_registry, specular_texture_config_, &tmp_mesh.specular_texture_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - texture_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    specular_texture_acquired = true;

    ret = texture_import_or_acquire(renderer_frontend_->renderer_backend_context, renderer_frontend_->texture_registry, normal_texture_config_, &tmp_mesh.normal_texture_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - texture_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(specular_texture_acquired) {
        ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, tmp_mesh.specular_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - Texture(Specular) rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(diffuse_texture_acquired) {
        ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, tmp_mesh.diffuse_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - Texture(Diffuse) rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(geometry_acquired) {
        ret_resource_pipeline = textured_geometry_resource_manager_resource_release(renderer_frontend_->textured_geometry_resource_manager, tmp_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(material_acquired) {
        ret_resource_registry = phong_material_registry_release(renderer_frontend_->phong_material_registry, tmp_mesh.phong_material_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_import_or_acquire(%s) - Material rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }

    return ret;
}

renderer_frontend_result_t renderer_frontend_textured_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* geometry_resource_name_, const char* material_resource_name_, const char* diffuse_texture_resource_name_, const char* specular_texture_resource_name_, const char* normal_texture_resource_name_, textured_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    textured_mesh_t tmp_mesh = { 0 };
    bool geometry_acquired = false;
    bool material_acquired = false;
    bool diffuse_texture_acquired = false;
    bool specular_texture_acquired = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(material_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(diffuse_texture_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(specular_texture_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(normal_texture_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = textured_geometry_resource_manager_resource_acquire(renderer_frontend_->textured_geometry_resource_manager, geometry_resource_name_, &tmp_mesh.geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - textured_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_acquired = true;

    ret_resource_registry = phong_material_registry_acquire(renderer_frontend_->phong_material_registry, material_resource_name_, &tmp_mesh.phong_material_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - phong_material_registry_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    material_acquired = true;

    ret_resource_registry = texture_registry_acquire(renderer_frontend_->texture_registry, diffuse_texture_resource_name_, &tmp_mesh.diffuse_texture_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - texture_registry_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    diffuse_texture_acquired = true;

    ret_resource_registry = texture_registry_acquire(renderer_frontend_->texture_registry, specular_texture_resource_name_, &tmp_mesh.specular_texture_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - texture_registry_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    specular_texture_acquired = true;

    ret_resource_registry = texture_registry_acquire(renderer_frontend_->texture_registry, normal_texture_resource_name_, &tmp_mesh.normal_texture_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - texture_registry_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(specular_texture_acquired) {
        ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, tmp_mesh.specular_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - Texture(Specular) rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(diffuse_texture_acquired) {
        ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, tmp_mesh.diffuse_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - Texture(Diffuse) rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(geometry_acquired) {
        ret_resource_pipeline = textured_geometry_resource_manager_resource_release(renderer_frontend_->textured_geometry_resource_manager, tmp_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    if(material_acquired) {
        ret_resource_registry = phong_material_registry_release(renderer_frontend_->phong_material_registry, tmp_mesh.phong_material_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_textured_mesh_acquire(%s) - Material rollback failed.", renderer_frontend_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_textured_mesh_release(renderer_frontend_t* renderer_frontend_, const textured_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool geometry_exists = false;
    bool material_exists = false;
    bool diffuse_texture_exists = false;
    bool specular_texture_exists = false;
    bool normal_texture_exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    // Preflight.
    ret_resource_pipeline = textured_geometry_resource_manager_resource_exists_by_id(renderer_frontend_->textured_geometry_resource_manager, mesh_->geometry_id, &geometry_exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - textured_geometry_resource_manager_resource_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_registry = phong_material_registry_exists_by_id(renderer_frontend_->phong_material_registry, mesh_->phong_material_id, &material_exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - phong_material_registry_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_registry = texture_registry_exists_by_id(renderer_frontend_->texture_registry, mesh_->diffuse_texture_id, &diffuse_texture_exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - texture_registry_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_registry = texture_registry_exists_by_id(renderer_frontend_->texture_registry, mesh_->specular_texture_id, &specular_texture_exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - texture_registry_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_registry = texture_registry_exists_by_id(renderer_frontend_->texture_registry, mesh_->normal_texture_id, &normal_texture_exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - texture_registry_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!geometry_exists || !material_exists || !diffuse_texture_exists || ! specular_texture_exists || ! normal_texture_exists) {
        ret = RENDERER_FRONTEND_BAD_OPERATION;
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - Provided mesh_ is not registered.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = textured_geometry_resource_manager_resource_release(renderer_frontend_->textured_geometry_resource_manager, mesh_->geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED; // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - textured_geometry_resource_manager_resource_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = phong_material_registry_release(renderer_frontend_->phong_material_registry, mesh_->phong_material_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;  // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - phong_material_registry_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, mesh_->diffuse_texture_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;  // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - texture_registry_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, mesh_->specular_texture_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;  // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - texture_registry_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, mesh_->normal_texture_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;  // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_textured_mesh_release(%s) - texture_registry_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_textured_mesh_local_aabb_get(const renderer_frontend_t* renderer_frontend_, const textured_mesh_t* mesh_, aabb_3d_t* out_aabb_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    aabb_3d_t tmp_aabb = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = textured_geometry_resource_manager_local_aabb_get(renderer_frontend_->textured_geometry_resource_manager, mesh_->geometry_id, &tmp_aabb);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_local_aabb_get(%s) - textured_geometry_resource_manager_local_aabb_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_ = tmp_aabb;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

renderer_frontend_result_t renderer_frontend_textured_mesh_aabb_mesh_create(renderer_frontend_t* renderer_frontend_, const textured_mesh_t* src_mesh_, vec4u8_t color_, line_mesh_t* out_mesh_) {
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
    ret_resource_pipeline = textured_geometry_resource_manager_resource_name_get(renderer_frontend_->textured_geometry_resource_manager, src_mesh_->geometry_id, &geometry_resource_name);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_aabb_mesh_create(%s) - textured_geometry_resource_manager_resource_name_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_create_from_c_string(geometry_resource_name, &aabb_resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = renderer_frontend_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_aabb_mesh_create(%s) - choco_string_create_from_c_string failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_concat_from_c_string("_textured_debug_aabb", aabb_resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = renderer_frontend_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_aabb_mesh_create(%s) - choco_string_concat_from_c_string failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    // Local AABB.
    ret_resource_pipeline = textured_geometry_resource_manager_local_aabb_get(renderer_frontend_->textured_geometry_resource_manager, src_mesh_->geometry_id, &local_aabb);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_aabb_mesh_create(%s) - textured_geometry_resource_manager_local_aabb_get failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_geometry = geometry_conversion_aabb_3d_to_line_vertices(&local_aabb, color_, aabb_vertices);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = renderer_frontend_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_aabb_mesh_create(%s) - geometry_conversion_aabb_3d_to_line_vertices failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_pipeline = line_geometry_resource_manager_resource_import(renderer_frontend_->line_geometry_resource_manager, choco_string_c_str(aabb_resource_name), aabb_vertices, AABB_LINE_VERTEX_COUNT, false, &debug_aabb_mesh.geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_textured_mesh_aabb_mesh_create(%s) - line_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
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

static renderer_frontend_result_t tgeo_import(textured_geometry_resource_manager_t* resource_manager_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, bool create_aabb_, uint16_t* out_geometry_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;

    fs_path_t* fs_path = NULL;

    uint16_t tmp_id = 0;
    size_t tmp_vertex_count = 0;
    size_t tmp_index_count = 0;
    textured_vertex_t* tmp_vertices = NULL;
    uint32_t* tmp_indices = NULL;
    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(subdirectory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = textured_geometry_resource_manager_resource_exists(resource_manager_, resource_name_, &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("tgeo_import(%s) - textured_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_pipeline = textured_geometry_resource_manager_resource_acquire(resource_manager_, resource_name_, &tmp_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("tgeo_import(%s) - textured_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_fs_path = fs_path_create(&fs_path, asset_root_path_, subdirectory_, resource_name_, "tgeo");
        if(FS_PATH_SUCCESS != ret_fs_path) {
            ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
            ERROR_MESSAGE("tgeo_import(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_loader = tgeo_loader_load(fs_path_fullpath_get(fs_path), &tmp_vertex_count, &tmp_vertices, &tmp_index_count, &tmp_indices);
        if(LOADER_SUCCESS != ret_loader) {
            ret = renderer_frontend_result_convert_loader(ret_loader);
            ERROR_MESSAGE("tgeo_import(%s) - tgeo_loader_load failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_resource_pipeline = textured_geometry_resource_manager_resource_import(resource_manager_, resource_name_, tmp_vertices, tmp_vertex_count, tmp_indices, tmp_index_count, create_aabb_, &tmp_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("tgeo_import(%s) - textured_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret) {
        return ret;
    }
    if(NULL != fs_path) {
        fs_path_destroy(&fs_path);
    }
    if(NULL != tmp_vertices && NULL != tmp_indices) {
        tgeo_loader_vertices_indices_destroy(&tmp_vertices, &tmp_indices);
    }
    return ret;
}

// TODO: untextured_meshと全く同じ処理なので共通モジュールに切り出すかを検討する
static renderer_frontend_result_t material_import(phong_material_registry_t* resource_registry_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, uint16_t* out_material_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;

    fs_path_t* fs_path = NULL;
    phong_material_config_t config = { 0 };

    uint16_t tmp_id = 0;
    phong_material_t material = { 0 };
    bool exists = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(resource_registry_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(subdirectory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_material_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    // Prepare.
    ret_resource_registry = phong_material_registry_exists(resource_registry_, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("material_import(%s) - phong_material_registry_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = phong_material_registry_acquire(resource_registry_, resource_name_, &tmp_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("material_import(%s) - phong_material_registry_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_fs_path = fs_path_create(&fs_path, asset_root_path_, subdirectory_, resource_name_, "phong_mat");
        if(FS_PATH_SUCCESS != ret_fs_path) {
            ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
            ERROR_MESSAGE("material_import(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_loader = phong_material_config_loader_load(fs_path_fullpath_get(fs_path), &config);
        if(LOADER_SUCCESS != ret_loader) {
            ret = renderer_frontend_result_convert_loader(ret_loader);
            ERROR_MESSAGE("material_import(%s) - phong_material_config_loader_load failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        material.ambient = config.ambient;
        material.diffuse = config.diffuse;
        material.shininess = config.shininess;
        material.specular = config.specular;

        ret_resource_registry = phong_material_registry_register(resource_registry_, resource_name_, &material, &tmp_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("material_import(%s) - phong_material_registry_register failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_material_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret) {
        return ret;
    }
    if(NULL != fs_path) {
        fs_path_destroy(&fs_path);
    }
    return ret;
}

static renderer_frontend_result_t texture_import(renderer_backend_context_t* backend_context_, texture_registry_t* resource_registry_, const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, const char* builtin_texture_name_, uint16_t* out_texture_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;

    fs_path_t* fs_path = NULL;

    uint16_t tmp_id = 0;
    bool exists = false;
    bool builtin_texture_required = false;
    const char* tmp_resource_name = NULL;
    texture_resource_t* tmp_texture_resource = NULL;
    texture_gpu_config_t gpu_config;
    texture_pixel_layout_t pixel_layout = { 0 };
    uint8_t* tmp_pixels = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_registry_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(subdirectory_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(builtin_texture_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    if('\0' == subdirectory_[0] && '\0' == resource_name_[0]) {
        builtin_texture_required = true;
    }
    tmp_resource_name = builtin_texture_required ? builtin_texture_name_ : resource_name_;

    // Prepare.
    ret_resource_registry = texture_registry_exists(resource_registry_, tmp_resource_name, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("texture_import(%s) - texture_registry_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(builtin_texture_required && !exists) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_import(%s) - Provided resource registry is corrupted.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = texture_registry_acquire(resource_registry_, tmp_resource_name, &tmp_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_import(%s) - texture_registry_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_fs_path = fs_path_create(&fs_path, asset_root_path_, subdirectory_, resource_name_, "bmp");
        if(FS_PATH_SUCCESS != ret_fs_path) {
            ret = renderer_frontend_result_convert_fs_path(ret_fs_path);
            ERROR_MESSAGE("texture_import(%s) - fs_path_create failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_loader = bmp_loader_load(fs_path_fullpath_get(fs_path), &pixel_layout, &tmp_pixels);
        if(LOADER_SUCCESS != ret_loader) {
            ret = renderer_frontend_result_convert_loader(ret_loader);
            ERROR_MESSAGE("texture_import(%s) - bmp_loader_load failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        // Texture Resource生成
        if(3 == pixel_layout.channel_count) {
            gpu_config.format = TEXTURE_FORMAT_RGB8;
        } else if(4 == pixel_layout.channel_count) {
            gpu_config.format = TEXTURE_FORMAT_RGBA8;
        } else {
            ret = RENDERER_FRONTEND_RUNTIME_ERROR;
            ERROR_MESSAGE("texture_import(%s) - Invalid texture channel count.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        gpu_config.mag_filter_config = TEXTURE_MAG_FILTER_CONFIG_NEAREST;
        gpu_config.min_filter_config = TEXTURE_MIN_FILTER_CONFIG_NEAREST;
        gpu_config.wrap_config_s_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
        gpu_config.wrap_config_t_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
        ret_texture = texture_resource_create(backend_context_, &gpu_config, pixel_layout.width, pixel_layout.height, tmp_pixels, &tmp_texture_resource);
        if(TEXTURE_SUCCESS != ret_texture) {
            ret = renderer_frontend_result_convert_texture(ret_texture);
            ERROR_MESSAGE("texture_import(%s) - texture_resource_create failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        bmp_loader_pixels_destroy(&tmp_pixels);

        ret_resource_registry = texture_registry_register(resource_registry_, tmp_resource_name, &tmp_texture_resource, &tmp_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_import(%s) - texture_registry_register failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_texture_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret) {
        return ret;
    }
    if(NULL != tmp_pixels) {
        bmp_loader_pixels_destroy(&tmp_pixels);
    }
    if(NULL != fs_path) {
        fs_path_destroy(&fs_path);
    }
    if(NULL != tmp_texture_resource) {
        texture_resource_destroy(&tmp_texture_resource);
    }
    return ret;
}

static renderer_frontend_result_t texture_import_or_acquire(const renderer_backend_context_t* backend_context_, texture_registry_t* registry_, const texture_import_config_t* import_config_, uint16_t* out_texture_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;
    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;

    texture_resource_t* tmp_texture_resource = NULL;
    texture_gpu_config_t gpu_config;
    texture_pixel_layout_t pixel_layout = { 0 };
    uint8_t* tmp_pixels = NULL;

    bool exists = false;
    uint16_t tmp_texture_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(RESOURCE_IMPORT_SOURCE_BUILTIN == import_config_->source_type) {
        if(MAX_BUILTIN_TEXTURE_COUNT <= import_config_->source.builtin.builtin_texture_id) {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("texture_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_resource_registry = texture_registry_exists_by_id(registry_, import_config_->source.builtin.builtin_texture_id, &exists);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry || !exists) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("texture_import_or_acquire(%s) - Builtin texture not found. Registry is corrupted.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_resource_registry = texture_registry_exists(registry_, choco_string_c_str(import_config_->resource_name), &exists);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_registry_exists failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    if(exists) {
        if(RESOURCE_IMPORT_SOURCE_BUILTIN == import_config_->source_type) {
            tmp_texture_id = import_config_->source.builtin.builtin_texture_id;
        } else {
            ret_resource_registry = texture_registry_acquire(registry_, choco_string_c_str(import_config_->resource_name), &tmp_texture_id);
            if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
                ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
                ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_registry_acquire failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            ret_loader = bmp_loader_load(choco_string_c_str(import_config_->source.file.file_fullpath), &pixel_layout, &tmp_pixels);
            if(LOADER_SUCCESS != ret_loader) {
                ret = renderer_frontend_result_convert_loader(ret_loader);
                ERROR_MESSAGE("texture_import_or_acquire(%s) - bmp_loader_load.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            // Texture Resource生成
            if(3 == pixel_layout.channel_count) {
                gpu_config.format = TEXTURE_FORMAT_RGB8;
            } else if(4 == pixel_layout.channel_count) {
                gpu_config.format = TEXTURE_FORMAT_RGBA8;
            } else {
                ret = RENDERER_FRONTEND_RUNTIME_ERROR;
                ERROR_MESSAGE("texture_import_or_acquire(%s) - Invalid texture channel count.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            gpu_config.mag_filter_config = TEXTURE_MAG_FILTER_CONFIG_NEAREST;
            gpu_config.min_filter_config = TEXTURE_MIN_FILTER_CONFIG_NEAREST;
            gpu_config.wrap_config_s_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
            gpu_config.wrap_config_t_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
            ret_texture = texture_resource_create(backend_context_, &gpu_config, pixel_layout.width, pixel_layout.height, tmp_pixels, &tmp_texture_resource);
            if(TEXTURE_SUCCESS != ret_texture) {
                ret = renderer_frontend_result_convert_texture(ret_texture);
                ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_resource_create failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            bmp_loader_pixels_destroy(&tmp_pixels);
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("texture_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_resource_registry = texture_registry_register(registry_, choco_string_c_str(import_config_->resource_name), &tmp_texture_resource, &tmp_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_registry_register failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_texture_id_ = tmp_texture_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_pixels) {
        if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            bmp_loader_pixels_destroy(&tmp_pixels);
        } else {
            general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
    }
    texture_resource_destroy(&tmp_texture_resource);
    return ret;
}

static renderer_frontend_result_t textured_geometry_import_or_acquire_from_import_config(textured_geometry_resource_manager_t* resource_manager_, const textured_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!textured_geometry_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("textured_geometry_import_or_acquire_from_import_config(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_pipeline = textured_geometry_resource_manager_resource_exists(resource_manager_, choco_string_c_str(import_config_->resource_name), &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("textured_geometry_import_or_acquire_from_import_config(%s) - textured_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_pipeline = textured_geometry_resource_manager_resource_acquire(resource_manager_, choco_string_c_str(import_config_->resource_name), &tmp_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("textured_geometry_import_or_acquire_from_import_config(%s) - textured_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_VERTICES == import_config_->source_type) {
            ret_resource_pipeline = textured_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), import_config_->source.indexed_data.vertices, import_config_->source.indexed_data.vertex_count, import_config_->source.indexed_data.indices, import_config_->source.indexed_data.index_count, import_config_->create_aabb, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("textured_geometry_import_or_acquire_from_import_config(%s) - textured_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("textured_geometry_import_or_acquire_from_import_config(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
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
