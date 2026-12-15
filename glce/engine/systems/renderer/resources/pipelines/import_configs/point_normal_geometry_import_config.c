// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/pipelines/import_configs/point_normal_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/point_normal_geometry_import_config_internal.h"

#include <stdbool.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/containers/choco_string.h"

#include "engine/io_utils/fs_path.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_err_utils.h"

// NOTE: asset_file_extension_はNULLを許可する
resource_pipeline_result_t point_normal_geometry_import_config_create_for_file_import(const char* resource_name_, const char* asset_root_path_, const char* asset_sub_directory_, const char* asset_filename_, const char* asset_file_extension_, bool create_aabb_, point_normal_geometry_import_config_t** out_config_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    point_normal_geometry_import_config_t* tmp_config = NULL;
    fs_path_t* tmp_fs_path = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_sub_directory_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_filename_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_config_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_config_, ret, RESOURCE_PIPELINE_BAD_OPERATION);

    ret_general_allocator = general_allocator_allocate(sizeof(point_normal_geometry_import_config_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_config);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = resource_pipeline_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_file_import(%s) - general_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_fs_path = fs_path_create(&tmp_fs_path, asset_root_path_, asset_sub_directory_, asset_filename_, asset_file_extension_);
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = resource_pipeline_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_file_import(%s) - fs_path_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_choco_string = choco_string_create_from_c_string(fs_path_fullpath_get(tmp_fs_path), &tmp_config->source.file.file_fullpath);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_pipeline_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_file_import(%s) - choco_string_create_from_c_string failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_choco_string = choco_string_create_from_c_string(resource_name_, &tmp_config->resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_pipeline_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_file_import(%s) - choco_string_create_from_c_string failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    tmp_config->create_aabb = create_aabb_;
    tmp_config->source_type = RESOURCE_IMPORT_SOURCE_FILE;
    fs_path_destroy(&tmp_fs_path);

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_import_config_is_valid(tmp_config)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_file_import(%s) - Result validation failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_config_ = tmp_config;
    tmp_config = NULL;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_fs_path) {
        fs_path_destroy(&tmp_fs_path);
    }
    if(NULL != tmp_config) {
        if(NULL != tmp_config->resource_name) {
            choco_string_destroy(&tmp_config->resource_name);
        }
        if(NULL != tmp_config->source.file.file_fullpath) {
            choco_string_destroy(&tmp_config->source.file.file_fullpath);
        }
        general_allocator_free((void**)&tmp_config, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    return ret;
}

resource_pipeline_result_t point_normal_geometry_import_config_create_for_vertex_import(const char* resource_name_, const point_normal_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, point_normal_geometry_import_config_t** out_config_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    point_normal_geometry_import_config_t* tmp_config = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_config_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_config_, ret, RESOURCE_PIPELINE_BAD_OPERATION);
    if(0 == vertex_count_) {
        ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_vertex_import(%s) - Provided vertex_count_ is not valid.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(point_normal_geometry_import_config_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_config);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = resource_pipeline_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_vertex_import(%s) - general_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_choco_string = choco_string_create_from_c_string(resource_name_, &tmp_config->resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_pipeline_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_vertex_import(%s) - choco_string_create_from_c_string failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    tmp_config->source_type = RESOURCE_IMPORT_SOURCE_VERTICES;
    tmp_config->create_aabb = create_aabb_;
    tmp_config->source.vertices.vertex_count = vertex_count_;
    tmp_config->source.vertices.vertices = vertices_;

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_import_config_is_valid(tmp_config)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_import_config_create_for_vertex_import(%s) - Result validation failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_config_ = tmp_config;
    tmp_config = NULL;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_config) {
        if(NULL != tmp_config->resource_name) {
            choco_string_destroy(&tmp_config->resource_name);
        }
        general_allocator_free((void**)&tmp_config, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    return ret;
}

void point_normal_geometry_import_config_destroy(point_normal_geometry_import_config_t** config_) {
    if(NULL == config_ || NULL == *config_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_import_config_is_valid(*config_)) {
        ERROR_MESSAGE("point_normal_geometry_import_config_destroy(%s) - Precondition validation failed.", resource_pipeline_result_to_str(RESOURCE_PIPELINE_DATA_CORRUPTED));
        return;
    }
#endif

    choco_string_destroy(&(*config_)->resource_name);
    if(RESOURCE_IMPORT_SOURCE_FILE == (*config_)->source_type) {
        choco_string_destroy(&(*config_)->source.file.file_fullpath);
    }
    general_allocator_free((void**)config_, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
}

bool point_normal_geometry_import_config_is_valid(const point_normal_geometry_import_config_t* config_) {
    if(NULL == config_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(config_)) {
        return false;
    }
    if(NULL == config_->resource_name) {
        return false;
    }
    if(!choco_string_is_valid(config_->resource_name)) {
        return false;
    }
    if(RESOURCE_IMPORT_SOURCE_FILE != config_->source_type && RESOURCE_IMPORT_SOURCE_VERTICES != config_->source_type) {
        return false;
    }
    if(RESOURCE_IMPORT_SOURCE_FILE == config_->source_type) {
        if(!choco_string_is_valid(config_->source.file.file_fullpath)) {
            return false;
        }
        if(config_->resource_name == config_->source.file.file_fullpath) {
            return false;
        }
    }
    if(RESOURCE_IMPORT_SOURCE_VERTICES == config_->source_type) {
        if(0 == config_->source.vertices.vertex_count || NULL == config_->source.vertices.vertices) {
            return false;
        }
    }
    return true;
}
