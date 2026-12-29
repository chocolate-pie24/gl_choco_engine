// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/loaders/tmesh_config_loader.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>  // for sscanf
#include <string.h>
#include <inttypes.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/containers/choco_string.h"

#include "engine/io_utils/fs_stream.h"
#include "engine/io_utils/glce_config_utility.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/core/loader_err_utils.h"

// ============================================================
// Private Constants
// ============================================================
static const char* const s_int64_scan_format = "%" SCNd64 " %c";

// ============================================================
// Private Function Declarations
// ============================================================
// Collection helpers
static loader_result_t line_parse(const choco_string_t* line_, bool* create_aabb_found_, bool* create_axis_found_, tmesh_config_t* config_);
static loader_result_t key_value_collect(const choco_string_t* line_, bool* create_aabb_found_, bool* create_axis_found_, tmesh_config_t* config_);
static loader_result_t value_store(char* dst_, size_t dst_buffer_size_, const char* value_);

// ============================================================
// Public API
// ============================================================

loader_result_t tmesh_config_loader_load(const char* config_fullpath_, tmesh_config_t* out_config_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    fs_stream_result_t ret_fs_stream = FS_STREAM_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    fs_stream_t* fs_stream = NULL;
    choco_string_t* line_string = NULL;
    tmesh_config_t tmp_config = { 0 };

    bool complete = false;
    size_t line_count = 0;

    bool create_aabb_found = false;
    bool create_axis_found = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(config_fullpath_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_config_, ret, LOADER_INVALID_ARGUMENT);
    if('\0' == config_fullpath_[0]) {
        ret = LOADER_INVALID_ARGUMENT;
        ERROR_MESSAGE("tmesh_config_loader_load(%s) - Provided config_fullpath_ is not valid.", loader_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    // リソース確保
    ret_fs_stream = fs_stream_create(&fs_stream, config_fullpath_, FS_OPEN_MODE_READ);
    if(FS_STREAM_SUCCESS != ret_fs_stream) {
        ret = loader_result_convert_fs_stream(ret_fs_stream);
        ERROR_MESSAGE("tmesh_config_loader_load(%s) - Failed to load tmesh config. reason=fs_stream_create, config_path='%s'", loader_result_to_str(ret), config_fullpath_);
        goto cleanup;
    }
    ret_choco_string = choco_string_default_create(&line_string);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = loader_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("tmesh_config_loader_load(%s) - Failed to load tmesh config. reason=choco_string_default_create_failed(line_string).", loader_result_to_str(ret));
        goto cleanup;
    }

    // config load処理
    while(!complete) {
        ret_fs_stream = fs_stream_text_file_line_read(fs_stream, line_string);
        if(FS_STREAM_EOF == ret_fs_stream) {
            complete = true;
            break;
        }
        if(FS_STREAM_SUCCESS != ret_fs_stream) {
            if(FS_STREAM_RUNTIME_ERROR == ret_fs_stream || FS_STREAM_UNDEFINED_ERROR == ret_fs_stream) {
                ret = LOADER_FILE_READ_ERROR; // line_readのRUNTIME_ERROR, UNDEFINED_ERRORはREAD_ERRORに変換する
            } else {
                ret = loader_result_convert_fs_stream(ret_fs_stream);
            }
            ERROR_MESSAGE("tmesh_config_loader_load(%s) - Failed to load tmesh config. reason=fs_stream_text_file_line_read_failed, next_line=%zu", loader_result_to_str(ret), line_count + 1);
            goto cleanup;
        }

        if(!size_add_checked(line_count, 1, &line_count)) {
            ret = LOADER_OVERFLOW;
            ERROR_MESSAGE("tmesh_config_loader_load(%s) - Failed to load tmesh config. reason=line_count_overflow, line_count=%zu", loader_result_to_str(ret), line_count);
            goto cleanup;
        }

        ret = line_parse(line_string, &create_aabb_found, &create_axis_found, &tmp_config);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("tmesh_config_loader_load(%s) - line_parse failed.", loader_result_to_str(ret));
            goto cleanup;
        }
    }

    // Result validation.
    if(!tmesh_config_is_valid(&tmp_config)) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("tmesh_config_loader_load(%s) - Invalid config.", loader_result_to_str(ret));
        goto cleanup;
    }

    // Output.
    *out_config_ = tmp_config;

    ret = LOADER_SUCCESS;

cleanup:
    if(LOADER_DATA_CORRUPTED != ret) {
        if(NULL != line_string) {
            choco_string_destroy(&line_string);
        }
        if(NULL != fs_stream) {
            fs_stream_destroy(&fs_stream, NULL);
        }
    }
    return ret;
}

// AI(Chat GPT) Generated.
bool tmesh_config_is_valid(const tmesh_config_t* config_) {
    if(NULL == config_) {
        return false;
    }
    if(1 != config_->config_file_version) {
        return false;
    }

    // String representation.
    if(NULL == memchr(config_->geometry_subdirectory, '\0', sizeof(config_->geometry_subdirectory)) ||
       NULL == memchr(config_->geometry_resource_name, '\0', sizeof(config_->geometry_resource_name)) ||
       NULL == memchr(config_->material_subdirectory, '\0', sizeof(config_->material_subdirectory)) ||
       NULL == memchr(config_->material_resource_name, '\0', sizeof(config_->material_resource_name)) ||
       NULL == memchr(config_->diffuse_subdirectory, '\0', sizeof(config_->diffuse_subdirectory)) ||
       NULL == memchr(config_->diffuse_resource_name, '\0', sizeof(config_->diffuse_resource_name)) ||
       NULL == memchr(config_->specular_subdirectory, '\0', sizeof(config_->specular_subdirectory)) ||
       NULL == memchr(config_->specular_resource_name, '\0', sizeof(config_->specular_resource_name)) ||
       NULL == memchr(config_->normal_subdirectory, '\0', sizeof(config_->normal_subdirectory)) ||
       NULL == memchr(config_->normal_resource_name, '\0', sizeof(config_->normal_resource_name))) {
        return false;
    }

    // Required fields.
    if('\0' == config_->geometry_subdirectory[0] ||
       '\0' == config_->geometry_resource_name[0] ||
       '\0' == config_->material_subdirectory[0] ||
       '\0' == config_->material_resource_name[0]) {
        return false;
    }

    // Optional texture map pairs.
    if(('\0' == config_->diffuse_subdirectory[0]) != ('\0' == config_->diffuse_resource_name[0])) {
        return false;
    }
    if(('\0' == config_->specular_subdirectory[0]) != ('\0' == config_->specular_resource_name[0])) {
        return false;
    }
    if(('\0' == config_->normal_subdirectory[0]) != ('\0' == config_->normal_resource_name[0])) {
        return false;
    }

    return true;
}

// ============================================================
// Collection helpers
// ============================================================

static loader_result_t line_parse(const choco_string_t* line_, bool* create_aabb_found_, bool* create_axis_found_, tmesh_config_t* config_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    glce_config_utility_line_type_t line_type = GLCE_CONFIG_UTILITY_LINE_TYPE_INVALID;

    IF_ARG_NULL_GOTO_CLEANUP(line_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, LOADER_INVALID_ARGUMENT);

    line_type = glce_config_utility_line_type_get(choco_string_c_str(line_), choco_string_length(line_));
    switch(line_type) {
    case GLCE_CONFIG_UTILITY_LINE_TYPE_BLANK:
        ret = LOADER_SUCCESS;
        break;
    case GLCE_CONFIG_UTILITY_LINE_TYPE_COMMENT:
        ret = LOADER_SUCCESS;
        break;
    case GLCE_CONFIG_UTILITY_LINE_TYPE_KEY_VALUE:
        ret = key_value_collect(line_, create_aabb_found_, create_axis_found_, config_);
        break;
    case GLCE_CONFIG_UTILITY_LINE_TYPE_INVALID:
        ret = LOADER_UNSUPPORTED_FILE;
        break;
    default:
        ret = LOADER_UNDEFINED_ERROR;
        break;
    }

cleanup:
    return ret;
}

static loader_result_t key_value_collect(const choco_string_t* line_, bool* create_aabb_found_, bool* create_axis_found_, tmesh_config_t* config_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    glce_config_utility_result_t ret_glce_config_utility = GLCE_CONFIG_UTILITY_INVALID_ARGUMENT;

    glce_config_utility_key_value_t key_value = { 0 };
    char extra = '\0';
    int version_parse_result = 0;
    int64_t tmp_version = 0;

    IF_ARG_NULL_GOTO_CLEANUP(line_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(create_aabb_found_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(create_axis_found_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, LOADER_INVALID_ARGUMENT);

    ret_glce_config_utility = glce_config_utility_key_value_parse(choco_string_c_str(line_), choco_string_length(line_), &key_value);
    if(GLCE_CONFIG_UTILITY_SUCCESS != ret_glce_config_utility) {
        ret = loader_result_convert_glce_config_utility(ret_glce_config_utility);
        ERROR_MESSAGE("key_value_collect(%s) - glce_config_utility_key_value_parse failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    if(choco_string_is_equal("geometry_subdirectory", key_value.key)) {
        ret = value_store(config_->geometry_subdirectory, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("geometry_resource_name", key_value.key)) {
        ret = value_store(config_->geometry_resource_name, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("material_subdirectory", key_value.key)) {
        ret = value_store(config_->material_subdirectory, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("material_resource_name", key_value.key)) {
        ret = value_store(config_->material_resource_name, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("diffuse_subdirectory", key_value.key)) {
        ret = value_store(config_->diffuse_subdirectory, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("diffuse_resource_name", key_value.key)) {
        ret = value_store(config_->diffuse_resource_name, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("specular_subdirectory", key_value.key)) {
        ret = value_store(config_->specular_subdirectory, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("specular_resource_name", key_value.key)) {
        ret = value_store(config_->specular_resource_name, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("normal_subdirectory", key_value.key)) {
        ret = value_store(config_->normal_subdirectory, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("normal_resource_name", key_value.key)) {
        ret = value_store(config_->normal_resource_name, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, key_value.value);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("key_value_collect(%s) - value_store failed. key = %s, value = %s.", loader_result_to_str(ret), key_value.key, key_value.value);
            goto cleanup;
        }
    } else if(choco_string_is_equal("version", key_value.key)) {
        if(0 != config_->config_file_version) {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("key_value_collect(%s) - Duplicate key. key = %s.", loader_result_to_str(ret), key_value.key);
            goto cleanup;
        }
        if(5 < strlen(key_value.value)) {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("key_value_collect(%s) - Invalid version string. version string = %s.", loader_result_to_str(ret), key_value.value);
            goto cleanup;
        }
        version_parse_result = sscanf(key_value.value, s_int64_scan_format, &tmp_version, &extra);
        if(1 != version_parse_result) {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("key_value_collect(%s) - parse failed.", loader_result_to_str(ret));
            goto cleanup;
        }
        if(0 >= tmp_version || UINT16_MAX < tmp_version) {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("key_value_collect(%s) - parse failed.", loader_result_to_str(ret));
            goto cleanup;
        }
        config_->config_file_version = (uint16_t)tmp_version;
    } else if(choco_string_is_equal("create_aabb", key_value.key)) {
        if(*create_aabb_found_) {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("key_value_collect(%s) - Duplicate key. key = %s.", loader_result_to_str(ret), key_value.key);
            goto cleanup;
        }
        if(choco_string_is_equal("true", key_value.value)) {
            config_->create_aabb = true;
        } else if(choco_string_is_equal("false", key_value.value)) {
            config_->create_aabb = false;
        } else {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("key_value_collect(%s) - parse failed.", loader_result_to_str(ret));
            goto cleanup;
        }
        *create_aabb_found_ = true;
    } else if(choco_string_is_equal("create_axis", key_value.key)) {
        if(*create_axis_found_) {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("key_value_collect(%s) - Duplicate key. key = %s.", loader_result_to_str(ret), key_value.key);
            goto cleanup;
        }
        if(choco_string_is_equal("true", key_value.value)) {
            config_->create_axis = true;
        } else if(choco_string_is_equal("false", key_value.value)) {
            config_->create_axis = false;
        } else {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("key_value_collect(%s) - parse failed.", loader_result_to_str(ret));
            goto cleanup;
        }
        *create_axis_found_ = true;
    } else {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("key_value_collect(%s) - Undefined key. key = %s", loader_result_to_str(ret), key_value.key);
        goto cleanup;
    }

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}

static loader_result_t value_store(char* dst_, size_t dst_buffer_size_, const char* value_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    size_t value_length = 0;

    IF_ARG_NULL_GOTO_CLEANUP(dst_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(value_, ret, LOADER_INVALID_ARGUMENT);
    if(0 == dst_buffer_size_) {
        ret = LOADER_INVALID_ARGUMENT;
        ERROR_MESSAGE("value_store(%s) - Provided dst_buffer_size_ is not valid.", loader_result_to_str(ret));
        goto cleanup;
    }
    if('\0' != dst_[0]) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("value_store(%s) - Duplicate key.", loader_result_to_str(ret));
        goto cleanup;
    }
    value_length = strlen(value_);
    if((value_length + 1) > dst_buffer_size_) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("value_store(%s) - Buffer size error.", loader_result_to_str(ret));
        goto cleanup;
    }

    memcpy(dst_, value_, value_length + 1);

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}
