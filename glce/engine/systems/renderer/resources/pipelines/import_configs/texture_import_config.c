// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/pipelines/import_configs/texture_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/texture_import_config_internal.h"

#include <stdbool.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/containers/choco_string.h"

#include "engine/io_utils/fs_path.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_err_utils.h"

// NOTE: asset_file_extension_はNULLを許可する
resource_pipeline_result_t texture_import_config_create_for_file_import(const char* resource_name_, const char* asset_root_path_, const char* asset_sub_directory_, const char* asset_filename_, const char* asset_file_extension_, texture_import_config_t** out_config_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    texture_import_config_t* tmp_config = NULL;
    fs_path_t* tmp_fs_path = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_sub_directory_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_filename_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_config_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_config_, ret, RESOURCE_PIPELINE_BAD_OPERATION);

    ret_general_allocator = general_allocator_allocate(sizeof(texture_import_config_t), GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_config);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = resource_pipeline_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("ui_geometry_import_config_create_for_file_import(%s) - general_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_fs_path = fs_path_create(&tmp_fs_path, asset_root_path_, asset_sub_directory_, asset_filename_, asset_file_extension_);
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = resource_pipeline_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("ui_geometry_import_config_create_for_file_import(%s) - fs_path_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_choco_string = choco_string_create_from_c_string(fs_path_fullpath_get(tmp_fs_path), &tmp_config->source.file.file_fullpath);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_pipeline_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("ui_geometry_import_config_create_for_file_import(%s) - choco_string_create_from_c_string failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_choco_string = choco_string_create_from_c_string(resource_name_, &tmp_config->resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_pipeline_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("ui_geometry_import_config_create_for_file_import(%s) - choco_string_create_from_c_string failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    tmp_config->source_type = RESOURCE_IMPORT_SOURCE_FILE;
    fs_path_destroy(&tmp_fs_path);

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_import_config_is_valid(tmp_config)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_geometry_import_config_create_for_file_import(%s) - Result validation failed.", resource_pipeline_result_to_str(ret));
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
        general_allocator_free((void**)&tmp_config, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
    }
    return ret;
}

resource_pipeline_result_t texture_import_config_create_for_solid_color_import(const char* resource_name_, uint8_t red_, uint8_t green_, uint8_t blue_, texture_import_config_t** out_config_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    texture_import_config_t* tmp_config = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_config_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_config_, ret, RESOURCE_PIPELINE_BAD_OPERATION);

    ret_general_allocator = general_allocator_allocate(sizeof(texture_import_config_t), GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_config);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = resource_pipeline_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("texture_import_config_create_for_solid_color_import(%s) - general_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_choco_string = choco_string_create_from_c_string(resource_name_, &tmp_config->resource_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_pipeline_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("texture_import_config_create_for_solid_color_import(%s) - choco_string_create_from_c_string failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    tmp_config->source_type = RESOURCE_IMPORT_SOURCE_TEXTURE_SOLID_COLOR;
    tmp_config->source.solid_color.red = red_;
    tmp_config->source.solid_color.green = green_;
    tmp_config->source.solid_color.blue = blue_;

    // 値をコピーするだけなのでresult validationは行わない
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
        general_allocator_free((void**)&tmp_config, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
    }
    return ret;
}

resource_pipeline_result_t texture_import_config_create_for_builtin_import(uint16_t builtin_texture_id_, texture_import_config_t** out_config_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    texture_import_config_t* tmp_config = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(out_config_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_config_, ret, RESOURCE_PIPELINE_BAD_OPERATION);
    if(MAX_BUILTIN_TEXTURE_COUNT <= builtin_texture_id_) {
        ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;
        ERROR_MESSAGE("texture_import_config_create_for_builtin_import(%s) - Provided builtin_texture_id_ is not valid.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(texture_import_config_t), GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_config);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = resource_pipeline_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("texture_import_config_create_for_builtin_import(%s) - general_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    tmp_config->source_type = RESOURCE_IMPORT_SOURCE_BUILTIN;
    tmp_config->source.builtin.builtin_texture_id = builtin_texture_id_;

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
        general_allocator_free((void**)&tmp_config, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
    }
    return ret;
}

void texture_import_config_destroy(texture_import_config_t** config_) {
    if(NULL == config_ || NULL == *config_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_import_config_is_valid(*config_)) {
        ERROR_MESSAGE("texture_import_config_destroy(%s) - Precondition validation failed.", resource_pipeline_result_to_str(RESOURCE_PIPELINE_DATA_CORRUPTED));
        return;
    }
#endif

    choco_string_destroy(&(*config_)->resource_name);
    if(RESOURCE_IMPORT_SOURCE_FILE == (*config_)->source_type) {
        choco_string_destroy(&(*config_)->source.file.file_fullpath);
    }
    general_allocator_free((void**)config_, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
}

bool texture_import_config_is_valid(const texture_import_config_t* config_) {
    if(NULL == config_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(config_)) {
        return false;
    }
    if(RESOURCE_IMPORT_SOURCE_BUILTIN != config_->source_type) {
        if(NULL == config_->resource_name) {
            return false;
        }
        if(!choco_string_is_valid(config_->resource_name)) {
            return false;
        }
    }
    if(RESOURCE_IMPORT_SOURCE_FILE != config_->source_type && RESOURCE_IMPORT_SOURCE_TEXTURE_SOLID_COLOR != config_->source_type && RESOURCE_IMPORT_SOURCE_BUILTIN != config_->source_type) {
        return false;
    }
    if(RESOURCE_IMPORT_SOURCE_BUILTIN == config_->source_type) {
        if(NULL != config_->resource_name) {
            return false;
        }
        if(MAX_BUILTIN_TEXTURE_COUNT <= config_->source.builtin.builtin_texture_id) {
            return false;
        }
    }
    if(RESOURCE_IMPORT_SOURCE_FILE == config_->source_type) {
        if(!choco_string_is_valid(config_->source.file.file_fullpath)) {
            return false;
        }
        if(config_->resource_name == config_->source.file.file_fullpath) {
            return false;
        }
    }
    return true;
}
