// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/model_3d/loader/model_3d_config_loader.h"

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <inttypes.h>
#include <string.h>
#include <stdio.h>  // for snprintf

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/io_utils/fs_path.h"
#include "engine/io_utils/fs_stream.h"
#include "engine/io_utils/glce_config_utility.h"

#include "engine/model_3d/core/model_3d_err_utils.h"

static const char* const s_int64_scan_format = "%" SCNd64 " %c";
static const char* const s_vec3f_scan_format = " [ %f , %f , %f ] %n";

static model_3d_result_t config_preload(const char* config_fullpath_, size_t* out_coordinate_count_, size_t* out_mesh_count_);

static model_3d_result_t version_load(const choco_string_t* line_, bool* version_loaded_, uint16_t* out_version);
static model_3d_result_t coordinate_section_load(fs_stream_t* fs_stream_, model_3d_coordinate_t* out_coordinate_, char out_coordinate_name_[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE]);
static model_3d_result_t mesh_section_load(fs_stream_t* fs_stream_, model_3d_mesh_binding_definition_t* out_mesh_binding_definition_);

model_3d_result_t model_3d_config_loader_load(const char* asset_root_path_, const char* subdirectory_, const char* resource_name_, model_3d_type_t model_type_, model_3d_config_t** out_config_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    fs_path_result_t ret_fs_path = FS_PATH_INVALID_ARGUMENT;
    fs_stream_result_t ret_fs_stream = FS_STREAM_INVALID_ARGUMENT;
    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    fs_path_t* fs_path = NULL;
    fs_stream_t* fs_stream = NULL;
    model_3d_config_t* tmp_config = NULL;
    choco_string_t* line_string = NULL;

    const char* extension = NULL;
    size_t mesh_count = 0;
    size_t coordinate_count = 0;
    size_t loaded_mesh_count = 0;
    size_t loaded_coordinate_count = 0;
    size_t coordinate_allocation_size = 0;
    size_t coordinate_names_allocation_size = 0;
    size_t mesh_binding_definition_allocation_size = 0;
    bool version_loaded = false;
    bool complete = false;
    bool close_success = false;
    glce_config_utility_line_type_t line_type;

    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(subdirectory_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_config_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_config_, ret, MODEL_3D_BAD_OPERATION);

    // Prepare.
    if(MODEL_3D_TYPE_TEXTURED == model_type_) {
        extension = "tmesh_model";
    } else if(MODEL_3D_TYPE_UNTEXTURED == model_type_) {
        extension = "umesh_model";
    } else {
        ret = MODEL_3D_INVALID_ARGUMENT;
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - Provided model_type_ is not valid.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_fs_path = fs_path_create(&fs_path, asset_root_path_, subdirectory_, resource_name_, extension);
    if(FS_PATH_SUCCESS != ret_fs_path) {
        ret = model_3d_result_convert_fs_path(ret_fs_path);
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - fs_path_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret = config_preload(fs_path_fullpath_get(fs_path), &coordinate_count, &mesh_count);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - config_preload failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    if(0 == coordinate_count || 0 == mesh_count) {
        // coordinate数もしくはmesh数が0はmodelを使用する必要はないため許容しない
        ret = MODEL_3D_UNSUPPORTED_FILE;
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - Invalid mesh_count or coordinate_count.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(sizeof(model_3d_coordinate_t), coordinate_count, &coordinate_allocation_size)) {
        ret = MODEL_3D_OVERFLOW;
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - Coordinate array overflow.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(sizeof(model_3d_mesh_binding_definition_t), mesh_count, &mesh_binding_definition_allocation_size)) {
        ret = MODEL_3D_OVERFLOW;
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - Mesh binding definitions array overflow.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(sizeof(model_3d_coordinate_name_t), coordinate_count, &coordinate_names_allocation_size)) {
        ret = MODEL_3D_OVERFLOW;
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - Coordinate names array overflow.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Resource Allocation.
    ret_general_allocator = general_allocator_allocate(sizeof(model_3d_config_t), GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_config);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_general_allocator = general_allocator_allocate(coordinate_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_config->coordinates);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_general_allocator = general_allocator_allocate(mesh_binding_definition_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_config->mesh_bindings);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_general_allocator = general_allocator_allocate(coordinate_names_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_config->coordinate_names);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Load.
    ret_fs_stream = fs_stream_create(&fs_stream, fs_path_fullpath_get(fs_path), FS_OPEN_MODE_READ);
    if(FS_STREAM_SUCCESS != ret_fs_stream) {
        ret = model_3d_result_convert_fs_stream(ret_fs_stream);
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - fs_stream_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_default_create(&line_string);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = model_3d_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - choco_string_default_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    while(!complete) {
        ret_fs_stream = fs_stream_text_file_line_read(fs_stream, line_string);
        if(FS_STREAM_EOF == ret_fs_stream) {
            if(!version_loaded) {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("model_3d_config_loader_load(%s) - Version not found.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            if(loaded_coordinate_count != coordinate_count || loaded_mesh_count != mesh_count) {
                ret = MODEL_3D_RUNTIME_ERROR;
                ERROR_MESSAGE("model_3d_config_loader_load(%s) - File changed after preload.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            complete = true;
            break;
        }
        if(FS_STREAM_SUCCESS != ret_fs_stream) {
            ret = model_3d_result_convert_fs_stream(ret_fs_stream);
            ERROR_MESSAGE("model_3d_config_loader_load(%s) - fs_stream_text_file_line_read failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }

        line_type = glce_config_utility_line_type_get(choco_string_c_str(line_string), choco_string_length(line_string));
        if(GLCE_CONFIG_UTILITY_LINE_TYPE_KEY_VALUE == line_type) {
            ret = version_load(line_string, &version_loaded, &tmp_config->config_file_version);
            if(MODEL_3D_SUCCESS != ret) {
                ERROR_MESSAGE("model_3d_config_loader_load(%s) - version_load failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        } else if(GLCE_CONFIG_UTILITY_LINE_TYPE_SECTION_BEGIN == line_type) {
            if(choco_string_is_equal(choco_string_c_str(line_string), "[mesh]")) {
                if(loaded_mesh_count >= mesh_count) {
                    ret = MODEL_3D_RUNTIME_ERROR;
                    ERROR_MESSAGE("model_3d_config_loader_load(%s) - File changed after preload.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                ret = mesh_section_load(fs_stream, &tmp_config->mesh_bindings[loaded_mesh_count]);
                if(MODEL_3D_SUCCESS != ret) {
                    ERROR_MESSAGE("model_3d_config_loader_load(%s) - mesh_section_load failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                loaded_mesh_count++;
            } else if(choco_string_is_equal(choco_string_c_str(line_string), "[coordinate]")) {
                if(loaded_coordinate_count >= coordinate_count) {
                    ret = MODEL_3D_RUNTIME_ERROR;
                    ERROR_MESSAGE("model_3d_config_loader_load(%s) - File changed after preload.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                ret = coordinate_section_load(fs_stream, &tmp_config->coordinates[loaded_coordinate_count], tmp_config->coordinate_names[loaded_coordinate_count].coordinate_name);
                if(MODEL_3D_SUCCESS != ret) {
                    ERROR_MESSAGE("model_3d_config_loader_load(%s) - coordinate_section_load failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                loaded_coordinate_count++;
            } else {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("model_3d_config_loader_load(%s) - Unsupported section name.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        } else if(GLCE_CONFIG_UTILITY_LINE_TYPE_BLANK != line_type && GLCE_CONFIG_UTILITY_LINE_TYPE_COMMENT != line_type) {
            ret = MODEL_3D_UNSUPPORTED_FILE;
            ERROR_MESSAGE("model_3d_config_loader_load(%s) - Unsupported file.", model_3d_result_to_str(ret));
            goto cleanup;
        }
    }

    fs_path_destroy(&fs_path);
    choco_string_destroy(&line_string);
    fs_stream_destroy(&fs_stream, &close_success);
    if(!close_success) {
        ret = MODEL_3D_RUNTIME_ERROR;
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - File close failed", model_3d_result_to_str(ret));
        goto cleanup;
    }

    tmp_config->model_type = model_type_;
    tmp_config->coordinate_count = coordinate_count;
    tmp_config->mesh_count = mesh_count;
    if(!model_3d_config_is_valid(tmp_config)) {
        ret = MODEL_3D_UNSUPPORTED_FILE;
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - Unsupported file.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    *out_config_ = tmp_config;
    tmp_config = NULL;

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    fs_path_destroy(&fs_path);
    choco_string_destroy(&line_string);
    fs_stream_destroy(&fs_stream, &close_success);
    if(!close_success) {
        ERROR_MESSAGE("model_3d_config_loader_load(%s) - File close failed", model_3d_result_to_str(MODEL_3D_RUNTIME_ERROR));
    }
    if(NULL != tmp_config) {
        if(NULL != tmp_config->coordinate_names) {
            general_allocator_free((void**)&tmp_config->coordinate_names, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
        }
        if(NULL != tmp_config->coordinates) {
            general_allocator_free((void**)&tmp_config->coordinates, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
        }
        if(NULL != tmp_config->mesh_bindings) {
            general_allocator_free((void**)&tmp_config->mesh_bindings, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
        }
        general_allocator_free((void**)&tmp_config, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    return ret;
}

void model_3d_config_destroy(model_3d_config_t** config_) {
    if(NULL == config_ || NULL == *config_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!model_3d_config_is_valid(*config_)) {
        ERROR_MESSAGE("model_3d_config_destroy(%s) - Provided *config_ is corrupted.", model_3d_result_to_str(MODEL_3D_DATA_CORRUPTED));
        return;
    }
#endif

    if(NULL != (*config_)->coordinates) {
        general_allocator_free((void**)&(*config_)->coordinates, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    if(NULL != (*config_)->mesh_bindings) {
        general_allocator_free((void**)&(*config_)->mesh_bindings, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    if(NULL != (*config_)->coordinate_names) {
        general_allocator_free((void**)&(*config_)->coordinate_names, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    general_allocator_free((void**)&(*config_), GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
}

// AI(Chat GPT) Generated.
bool model_3d_mesh_binding_definition_is_valid(const model_3d_mesh_binding_definition_t* definition_) {

    if(NULL == definition_) {
        return false;
    }

    if(0 == definition_->coordinate_id) {
        return false;
    }

    // String representation.
    if(NULL == memchr(
            definition_->mesh_subdirectory, '\0',
            sizeof(definition_->mesh_subdirectory)) ||
       NULL == memchr(
            definition_->mesh_resource_name, '\0',
            sizeof(definition_->mesh_resource_name))) {
        return false;
    }

    // Required fields.
    if('\0' == definition_->mesh_subdirectory[0] ||
       '\0' == definition_->mesh_resource_name[0]) {
        return false;
    }

    return true;
}

// AI(Chat GPT) Generated.
// configファイルはuntrusted boundaryであるためENABLE_VALID_DEEPは使用せず全ビルド条件でDEEP validationを行う
bool model_3d_config_is_valid(const model_3d_config_t* config_) {
    size_t allocation_size = 0;

    if(NULL == config_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(config_)) {
        return false;
    }

    // Configuration metadata.
    if(!model_3d_type_is_valid(config_->model_type) ||
       1 != config_->config_file_version) {
        return false;
    }

    // Array representation.
    if(0 == config_->coordinate_count ||
       0 == config_->mesh_count ||
       NULL == config_->coordinates ||
       NULL == config_->mesh_bindings ||
       NULL == config_->coordinate_names) {
        return false;
    }

    if(!size_mul_checked(
            config_->coordinate_count,
            sizeof(model_3d_coordinate_t),
            &allocation_size)) {
        return false;
    }
    if(!size_mul_checked(
            config_->mesh_count,
            sizeof(model_3d_mesh_binding_definition_t),
            &allocation_size)) {
        return false;
    }
    if(!size_mul_checked(
            config_->coordinate_count,
            sizeof(model_3d_coordinate_name_t),
            &allocation_size)) {
        return false;
    }

    // Owned array allocation.
    if(!general_allocator_ptr_is_allocated(config_->coordinates) ||
    !general_allocator_ptr_is_allocated(config_->mesh_bindings) ||
    !general_allocator_ptr_is_allocated(config_->coordinate_names)) {
        return false;
    }

    // Ownership relation.
    if((const void*)config_ == (const void*)config_->coordinates ||
    (const void*)config_ == (const void*)config_->mesh_bindings ||
    (const void*)config_ == (const void*)config_->coordinate_names ||
    (const void*)config_->coordinates ==
        (const void*)config_->mesh_bindings ||
    (const void*)config_->coordinates ==
        (const void*)config_->coordinate_names ||
    (const void*)config_->mesh_bindings ==
        (const void*)config_->coordinate_names) {
        return false;
    }

    // Coordinate validation.
    for(size_t i = 0; i != config_->coordinate_count; ++i) {
        if(0 == config_->coordinates[i].coordinate_id ||
           !model_3d_coordinate_is_valid(config_->coordinates[i])) {
            return false;
        }

        if(NULL == memchr(
                config_->coordinate_names[i].coordinate_name,
                '\0',
                sizeof(config_->coordinate_names[i].coordinate_name)) ||
        '\0' == config_->coordinate_names[i].coordinate_name[0]) {
            return false;
        }
    }

    // Mesh binding validation.
    for(size_t i = 0; i != config_->mesh_count; ++i) {
        if(!model_3d_mesh_binding_definition_is_valid(
                &config_->mesh_bindings[i])) {
            return false;
        }

        if(config_->coordinate_count <
        config_->mesh_bindings[i].coordinate_id) {
            return false;
        }
    }

    return true;
}

static model_3d_result_t config_preload(const char* config_fullpath_, size_t* out_coordinate_count_, size_t* out_mesh_count_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    fs_stream_result_t ret_fs_stream = FS_STREAM_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    fs_stream_t* fs_stream = NULL;
    choco_string_t* line_string = NULL;

    bool complete = false;
    bool close_success = false;
    size_t tmp_mesh_count = 0;
    size_t tmp_coordinate_count = 0;

    IF_ARG_NULL_GOTO_CLEANUP(config_fullpath_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_coordinate_count_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_count_, ret, MODEL_3D_INVALID_ARGUMENT);

    ret_fs_stream = fs_stream_create(&fs_stream, config_fullpath_, FS_OPEN_MODE_READ);
    if(FS_STREAM_SUCCESS != ret_fs_stream) {
        ret = model_3d_result_convert_fs_stream(ret_fs_stream);
        ERROR_MESSAGE("config_preload(%s) - fs_stream_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_default_create(&line_string);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = model_3d_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("config_preload(%s) - choco_string_default_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    while(!complete) {
        ret_fs_stream = fs_stream_text_file_line_read(fs_stream, line_string);
        if(FS_STREAM_EOF == ret_fs_stream) {
            complete = true;
            break;
        }
        if(FS_STREAM_SUCCESS != ret_fs_stream) {
            ret = model_3d_result_convert_fs_stream(ret_fs_stream);
            ERROR_MESSAGE("config_preload(%s) - fs_stream_text_file_line_read failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }
        if(choco_string_is_equal("[coordinate]", choco_string_c_str(line_string))) {
            if(!size_add_checked(tmp_coordinate_count, 1, &tmp_coordinate_count)) {
                ret = MODEL_3D_OVERFLOW;
                ERROR_MESSAGE("config_preload(%s) - Coordinate count overflow.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        }
        if(choco_string_is_equal("[mesh]", choco_string_c_str(line_string))) {
            if(!size_add_checked(tmp_mesh_count, 1, &tmp_mesh_count)) {
                ret = MODEL_3D_OVERFLOW;
                ERROR_MESSAGE("config_preload(%s) - Mesh count overflow.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        }
    }

    *out_coordinate_count_ = tmp_coordinate_count;
    *out_mesh_count_ = tmp_mesh_count;

    fs_stream_destroy(&fs_stream, NULL);
    choco_string_destroy(&line_string);

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    fs_stream_destroy(&fs_stream, &close_success);
    if(!close_success) {
        // NOTE: エラーコードの上書きはしない, close failureはエラーメッセージ表示のみで実質無視される
        ERROR_MESSAGE("config_preload(%s) - File close failed.", model_3d_result_to_str(MODEL_3D_RUNTIME_ERROR));
    }
    choco_string_destroy(&line_string);
    return ret;
}

static model_3d_result_t version_load(const choco_string_t* line_, bool* version_loaded_, uint16_t* out_version){
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    glce_config_utility_result_t ret_glce_config_utility = GLCE_CONFIG_UTILITY_INVALID_ARGUMENT;

    glce_config_utility_key_value_t key_value = { 0 };
    char extra = '\0';
    int version_parse_result = 0;
    int64_t tmp_version = 0;

    IF_ARG_NULL_GOTO_CLEANUP(line_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(version_loaded_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_version, ret, MODEL_3D_INVALID_ARGUMENT);

    ret_glce_config_utility = glce_config_utility_key_value_parse(choco_string_c_str(line_), choco_string_length(line_), &key_value);
    if(GLCE_CONFIG_UTILITY_SUCCESS != ret_glce_config_utility) {
        ret = model_3d_result_convert_glce_config_utility(ret_glce_config_utility);
        ERROR_MESSAGE("version_load(%s) - glce_config_utility_key_value_parse failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    if(choco_string_is_equal("version", key_value.key)) {
        if(*version_loaded_) {
            ret = MODEL_3D_UNSUPPORTED_FILE;
            ERROR_MESSAGE("version_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
            goto cleanup;
        }
        if(5 < strlen(key_value.value)) {
            ret = MODEL_3D_UNSUPPORTED_FILE;
            ERROR_MESSAGE("version_load(%s) - Invalid version string. version string = %s.", model_3d_result_to_str(ret), key_value.value);
            goto cleanup;
        }
        version_parse_result = sscanf(key_value.value, s_int64_scan_format, &tmp_version, &extra);
        if(1 != version_parse_result) {
            ret = MODEL_3D_UNSUPPORTED_FILE;
            ERROR_MESSAGE("version_load(%s) - parse failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }
        if(0 >= tmp_version || UINT16_MAX < tmp_version) {
            ret = MODEL_3D_UNSUPPORTED_FILE;
            ERROR_MESSAGE("version_load(%s) - parse failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret = MODEL_3D_UNSUPPORTED_FILE;
        ERROR_MESSAGE("version_load(%s) - Undefined key. key = %s", model_3d_result_to_str(ret), key_value.key);
        goto cleanup;
    }

    *version_loaded_ = true;
    *out_version = (uint16_t)tmp_version;

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

// [coordinate]の次の行からをパースする
static model_3d_result_t coordinate_section_load(fs_stream_t* fs_stream_, model_3d_coordinate_t* out_coordinate_, char out_coordinate_name_[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE]) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    fs_stream_result_t ret_fs_stream = FS_STREAM_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;
    glce_config_utility_result_t ret_glce_config_utility = GLCE_CONFIG_UTILITY_INVALID_ARGUMENT;

    choco_string_t* line_string = NULL;

    bool complete = false;
    glce_config_utility_key_value_t key_value = { 0 };
    char extra = '\0';
    int parse_result = 0;
    glce_config_utility_line_type_t type;

    bool id_loaded = false;
    int64_t tmp_id = 0;

    bool parent_loaded = false;
    int64_t tmp_parent = 0;

    bool translate_loaded = false;
    vec3f_t tmp_translate = { 0 };

    bool rotation_loaded = false;
    vec3f_t tmp_rotation = { 0 };

    bool name_loaded = false;
    char tmp_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE] = { 0 };

    int comsumed = -1;  // sscanf()の%nより前に読み取った文字数

    IF_ARG_NULL_GOTO_CLEANUP(fs_stream_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_coordinate_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_coordinate_name_, ret, MODEL_3D_INVALID_ARGUMENT);

    ret_choco_string = choco_string_default_create(&line_string);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = model_3d_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("coordinate_section_load(%s) - choco_string_default_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    while(!complete) {
        ret_fs_stream = fs_stream_text_file_line_read(fs_stream_, line_string);
        if(FS_STREAM_SUCCESS != ret_fs_stream) {
            if(FS_STREAM_EOF == ret_fs_stream) {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("coordinate_section_load(%s) - Unsupported file format.", model_3d_result_to_str(ret));
                goto cleanup;
            } else {
                ret = model_3d_result_convert_fs_stream(ret_fs_stream);
                ERROR_MESSAGE("coordinate_section_load(%s) - fs_stream_text_file_line_read failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        }

        type = glce_config_utility_line_type_get(choco_string_c_str(line_string), choco_string_length(line_string));
        if(GLCE_CONFIG_UTILITY_LINE_TYPE_KEY_VALUE == type) {
            glce_config_utility_key_value_reset(&key_value);
            ret_glce_config_utility = glce_config_utility_key_value_parse(choco_string_c_str(line_string), choco_string_length(line_string), &key_value);
            if(GLCE_CONFIG_UTILITY_SUCCESS != ret_glce_config_utility) {
                ret = model_3d_result_convert_glce_config_utility(ret_glce_config_utility);
                ERROR_MESSAGE("coordinate_section_load(%s) - glce_config_utility_key_value_parse failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            if(choco_string_is_equal("id", key_value.key)) {
                if(id_loaded) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
                    goto cleanup;
                }
                if(5 < strlen(key_value.value)) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - Invalid version string. version string = %s.", model_3d_result_to_str(ret), key_value.value);
                    goto cleanup;
                }
                parse_result = sscanf(key_value.value, s_int64_scan_format, &tmp_id, &extra);
                if(1 != parse_result) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                if(0 >= tmp_id || UINT16_MAX < tmp_id) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                id_loaded = true;
            } else if(choco_string_is_equal("parent", key_value.key)) {
                if(parent_loaded) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
                    goto cleanup;
                }
                if(5 < strlen(key_value.value)) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - Invalid version string. version string = %s.", model_3d_result_to_str(ret), key_value.value);
                    goto cleanup;
                }
                parse_result = sscanf(key_value.value, s_int64_scan_format, &tmp_parent, &extra);
                if(1 != parse_result) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                if(0 > tmp_parent || UINT16_MAX < tmp_parent) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                parent_loaded = true;
            } else if(choco_string_is_equal("translate", key_value.key)) {
                if(translate_loaded) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
                    goto cleanup;
                }
                comsumed = -1;
                parse_result = sscanf(key_value.value, s_vec3f_scan_format, &tmp_translate.elem[0], &tmp_translate.elem[1], &tmp_translate.elem[2], &comsumed);
                if(3 != parse_result || 0 > comsumed || (size_t)comsumed != strlen(key_value.value)) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                translate_loaded = true;
            } else if(choco_string_is_equal("rotation", key_value.key)) {
                if(rotation_loaded) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
                    goto cleanup;
                }
                comsumed = -1;
                parse_result = sscanf(key_value.value, s_vec3f_scan_format, &tmp_rotation.elem[0], &tmp_rotation.elem[1], &tmp_rotation.elem[2], &comsumed);
                if(3 != parse_result || 0 > comsumed || (size_t)comsumed != strlen(key_value.value)) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                rotation_loaded = true;
            } else if(choco_string_is_equal("name", key_value.key)) {
                if(name_loaded) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
                    goto cleanup;
                }
                comsumed = -1;
                comsumed = snprintf(tmp_name, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, "%s", key_value.value);
                if(comsumed < 0 || comsumed >= GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("coordinate_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                name_loaded = true;
            } else {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("coordinate_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        } else if(GLCE_CONFIG_UTILITY_LINE_TYPE_SECTION_END == type) {
            if(!choco_string_is_equal("[/coordinate]", choco_string_c_str(line_string))) {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("coordinate_section_load(%s) - Unexpected end section.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            if(!id_loaded || !parent_loaded || !translate_loaded || !rotation_loaded || !name_loaded) {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("coordinate_section_load(%s) - Missing configuration value.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            complete = true;
        } else if(GLCE_CONFIG_UTILITY_LINE_TYPE_BLANK != type && GLCE_CONFIG_UTILITY_LINE_TYPE_COMMENT != type) {
            ret = MODEL_3D_UNSUPPORTED_FILE;
            ERROR_MESSAGE("coordinate_section_load(%s) - Unsupported file.", model_3d_result_to_str(ret));
            goto cleanup;
        }
    }

    out_coordinate_->coordinate_id = (uint16_t)tmp_id;
    out_coordinate_->parent_coordinate_id = (uint16_t)tmp_parent;
    out_coordinate_->rotation = tmp_rotation;
    out_coordinate_->translate = tmp_translate;
    snprintf(out_coordinate_name_, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, "%s", tmp_name);

    choco_string_destroy(&line_string);

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    choco_string_destroy(&line_string);
    return ret;
}

static model_3d_result_t mesh_section_load(fs_stream_t* fs_stream_, model_3d_mesh_binding_definition_t* out_mesh_binding_definition_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    fs_stream_result_t ret_fs_stream = FS_STREAM_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;
    glce_config_utility_result_t ret_glce_config_utility = GLCE_CONFIG_UTILITY_INVALID_ARGUMENT;

    choco_string_t* line_string = NULL;

    bool complete = false;
    glce_config_utility_key_value_t key_value = { 0 };
    char extra = '\0';
    int parse_result = 0;
    int comsumed = -1;
    glce_config_utility_line_type_t type;

    bool id_loaded = false;
    int64_t tmp_id = 0;

    bool name_loaded = false;
    char tmp_name[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE] = { 0 };

    bool mesh_subdirectory_loaded = false;
    char tmp_mesh_subdirectory[GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE] = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(fs_stream_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_binding_definition_, ret, MODEL_3D_INVALID_ARGUMENT);

    ret_choco_string = choco_string_default_create(&line_string);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = model_3d_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("mesh_section_load(%s) - choco_string_default_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    while(!complete) {
        ret_fs_stream = fs_stream_text_file_line_read(fs_stream_, line_string);
        if(FS_STREAM_SUCCESS != ret_fs_stream) {
            if(FS_STREAM_EOF == ret_fs_stream) {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("mesh_section_load(%s) - Unsupported file format.", model_3d_result_to_str(ret));
                goto cleanup;
            } else {
                ret = model_3d_result_convert_fs_stream(ret_fs_stream);
                ERROR_MESSAGE("mesh_section_load(%s) - fs_stream_text_file_line_read failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        }
        type = glce_config_utility_line_type_get(choco_string_c_str(line_string), choco_string_length(line_string));
        if(GLCE_CONFIG_UTILITY_LINE_TYPE_KEY_VALUE == type) {
            glce_config_utility_key_value_reset(&key_value);
            ret_glce_config_utility = glce_config_utility_key_value_parse(choco_string_c_str(line_string), choco_string_length(line_string), &key_value);
            if(GLCE_CONFIG_UTILITY_SUCCESS != ret_glce_config_utility) {
                ret = model_3d_result_convert_glce_config_utility(ret_glce_config_utility);
                ERROR_MESSAGE("mesh_section_load(%s) - glce_config_utility_key_value_parse failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            if(choco_string_is_equal("coordinate_id", key_value.key)) {
                if(id_loaded) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("mesh_section_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
                    goto cleanup;
                }
                if(5 < strlen(key_value.value)) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("mesh_section_load(%s) - Invalid version string. version string = %s.", model_3d_result_to_str(ret), key_value.value);
                    goto cleanup;
                }
                parse_result = sscanf(key_value.value, s_int64_scan_format, &tmp_id, &extra);
                if(1 != parse_result) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("mesh_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                if(0 >= tmp_id || UINT16_MAX < tmp_id) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("mesh_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                id_loaded = true;
            } else if(choco_string_is_equal("name", key_value.key)) {
                if(name_loaded) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("mesh_section_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
                    goto cleanup;
                }
                comsumed = -1;
                comsumed = snprintf(tmp_name, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, "%s", key_value.value);
                if(comsumed < 0 || comsumed >= GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("mesh_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                name_loaded = true;
            } else if(choco_string_is_equal("mesh_subdirectory", key_value.key)) {
                if(mesh_subdirectory_loaded) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("mesh_section_load(%s) - Duplicate key. key = %s.", model_3d_result_to_str(ret), key_value.key);
                    goto cleanup;
                }
                comsumed = -1;
                comsumed = snprintf(tmp_mesh_subdirectory, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, "%s", key_value.value);
                if(comsumed < 0 || comsumed >= GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE) {
                    ret = MODEL_3D_UNSUPPORTED_FILE;
                    ERROR_MESSAGE("mesh_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                    goto cleanup;
                }
                mesh_subdirectory_loaded = true;
            } else {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("mesh_section_load(%s) - parse failed.", model_3d_result_to_str(ret));
                goto cleanup;
            }
        } else if(GLCE_CONFIG_UTILITY_LINE_TYPE_SECTION_END == type) {
            if(!choco_string_is_equal("[/mesh]", choco_string_c_str(line_string))) {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("mesh_section_load(%s) - Unexpected end section.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            if(!id_loaded || !name_loaded || !mesh_subdirectory_loaded) {
                ret = MODEL_3D_UNSUPPORTED_FILE;
                ERROR_MESSAGE("mesh_section_load(%s) - Missing configuration value.", model_3d_result_to_str(ret));
                goto cleanup;
            }
            complete = true;
        } else if(GLCE_CONFIG_UTILITY_LINE_TYPE_BLANK != type && GLCE_CONFIG_UTILITY_LINE_TYPE_COMMENT != type) {
            ret = MODEL_3D_UNSUPPORTED_FILE;
            ERROR_MESSAGE("mesh_section_load(%s) - Unsupported file.", model_3d_result_to_str(ret));
            goto cleanup;
        }
    }

    out_mesh_binding_definition_->coordinate_id = (uint16_t)tmp_id;
    snprintf(out_mesh_binding_definition_->mesh_resource_name, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, "%s", tmp_name);
    snprintf(out_mesh_binding_definition_->mesh_subdirectory, GLCE_CONFIG_UTILITY_TOKEN_BUFFER_SIZE, "%s", tmp_mesh_subdirectory);

    choco_string_destroy(&line_string);

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    choco_string_destroy(&line_string);
    return ret;
}
