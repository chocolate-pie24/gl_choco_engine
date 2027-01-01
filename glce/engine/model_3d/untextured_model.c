// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/model_3d/untextured_model.h"

#include "config/build_config.h"

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/containers/choco_string.h"

#include "engine/model_3d/core/model_3d_types.h"
#include "engine/model_3d/core/model_3d_err_utils.h"
#include "engine/model_3d/loader/model_3d_config_loader.h"
#include "engine/model_3d/transform_tree/model_3d_transform_tree.h"
#include "engine/model_3d/mesh_map/untextured_model_mesh_map.h"

struct untextured_model {
    model_3d_transform_tree_t* transform_tree;
    untextured_model_mesh_map_t* mesh_map;
};

static model_3d_result_t model_descriptor_create(const model_3d_config_t* model_config_, model_description_t** out_descriptor_);

model_3d_result_t untextured_model_create(
    renderer_frontend_t* renderer_frontend_,
    const char* asset_root_path_,
    const char* model_subdirectory_,
    const char* model_resource_name_,
    bool create_debug_aabb_,
    vec4u8_t debug_aabb_color_,
    untextured_model_t** out_model_,
    model_description_t** out_description_) {

    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    untextured_model_t* tmp_model = NULL;
    model_description_t* tmp_descriptor = NULL;
    model_3d_config_t* model_config = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(asset_root_path_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_subdirectory_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_resource_name_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_model_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_model_, ret, MODEL_3D_BAD_OPERATION);
    IF_ARG_NULL_GOTO_CLEANUP(out_description_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_description_, ret, MODEL_3D_BAD_OPERATION);

    ret_general_allocator = general_allocator_allocate(sizeof(untextured_model_t), GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_model);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("untextured_model_create(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    ret = model_3d_config_loader_load(asset_root_path_, model_subdirectory_, model_resource_name_, MODEL_3D_TYPE_UNTEXTURED, &model_config);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_create(%s) - model_3d_config_loader_load failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    ret = model_3d_transform_tree_create(model_config->coordinate_count, model_config->coordinates, &tmp_model->transform_tree);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_create(%s) - model_3d_transform_tree_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    ret = untextured_model_mesh_map_create(renderer_frontend_, asset_root_path_, model_config, create_debug_aabb_, debug_aabb_color_, &tmp_model->mesh_map);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_create(%s) - untextured_model_mesh_map_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    ret = model_descriptor_create(model_config, &tmp_descriptor);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_create(%s) - model_descriptor_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!untextured_model_is_valid(tmp_model)) {
        ret = MODEL_3D_DATA_CORRUPTED;
        ERROR_MESSAGE("untextured_model_create(%s) - Result validation failed for tmp_model.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    if(!model_description_is_valid(tmp_descriptor)) {
        ret = MODEL_3D_DATA_CORRUPTED;
        ERROR_MESSAGE("untextured_model_create(%s) - Result validation failed for tmp_descriptor.", model_3d_result_to_str(ret));
        goto cleanup;
    }
#endif

    model_3d_config_destroy(&model_config);

    *out_description_ = tmp_descriptor;
    *out_model_ = tmp_model;
    tmp_descriptor = NULL;
    tmp_model = NULL;

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_descriptor) {
        model_description_destroy(&tmp_descriptor);
    }
    if(NULL != tmp_model && NULL != tmp_model->mesh_map) {
        ret = untextured_model_mesh_map_destroy(renderer_frontend_, &tmp_model->mesh_map);
        if(MODEL_3D_SUCCESS != ret) {
            ret = MODEL_3D_DATA_CORRUPTED;
            ERROR_MESSAGE("untextured_model_create(%s) - Mesh map rollback failed.", model_3d_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_model && NULL != tmp_model->transform_tree) {
        model_3d_transform_tree_destroy(&tmp_model->transform_tree);
    }
    if(NULL != model_config) {
        model_3d_config_destroy(&model_config);
    }
    if(NULL != tmp_model) {
        general_allocator_free((void**)&tmp_model, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    return ret;
}

model_3d_result_t untextured_model_destroy(renderer_frontend_t* renderer_frontend_, untextured_model_t** model_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(model_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*model_, ret, MODEL_3D_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!untextured_model_is_valid(*model_)) {
        ret = MODEL_3D_DATA_CORRUPTED;
        ERROR_MESSAGE("untextured_model_destroy(%s) - Precondition validation failed for *model_.", model_3d_result_to_str(ret));
        goto cleanup;
    }
#endif

    model_3d_transform_tree_destroy(&(*model_)->transform_tree);

    ret = untextured_model_mesh_map_destroy(renderer_frontend_, &(*model_)->mesh_map);
    if(MODEL_3D_SUCCESS != ret) {
        ret = MODEL_3D_DATA_CORRUPTED;
        ERROR_MESSAGE("untextured_model_destroy(%s) - Mesh map destroy failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    general_allocator_free((void**)model_, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

void model_description_destroy(model_description_t** description_) {
    if(NULL == description_ || NULL == *description_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!model_description_is_valid(*description_)) {
        ERROR_MESSAGE("model_description_destroy(%s) - Precondition validation failed for *description_.", model_3d_result_to_str(MODEL_3D_DATA_CORRUPTED));
        return;
    }
#endif

    for(size_t i = 0; i != (*description_)->coordinate_count; ++i) {
        choco_string_destroy(&(*description_)->coordinate_descriptions[i].coordinate_name);
    }
    for(size_t i = 0; i != (*description_)->mesh_count; ++i) {
        choco_string_destroy(&(*description_)->mesh_descriptions[i].resource_name);
    }
    general_allocator_free((void**)&(*description_)->coordinate_descriptions, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    general_allocator_free((void**)&(*description_)->mesh_descriptions, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    general_allocator_free((void**)description_, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
}

model_3d_result_t untextured_model_render_packet_push(const untextured_model_t* model_, bool show_debug_aabb_, render_packet_t* packet_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(model_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(packet_, ret, MODEL_3D_INVALID_ARGUMENT);

    ret = untextured_model_mesh_map_render_packet_push(model_->mesh_map, model_->transform_tree, show_debug_aabb_, packet_);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_render_packet_push(%s) - untextured_model_mesh_map_render_packet_push failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

model_3d_result_t untextured_model_draw_request_count_get(const untextured_model_t* model_, bool show_debug_aabb_, untextured_model_draw_request_count_t* out_request_count_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    untextured_model_draw_request_count_t request_count = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(model_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_request_count_, ret, MODEL_3D_INVALID_ARGUMENT);

    ret = untextured_model_mesh_map_draw_request_count_get(model_->mesh_map, show_debug_aabb_, &request_count);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_draw_request_count_get(%s) - untextured_model_mesh_map_draw_request_count_get failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    *out_request_count_ = request_count;

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

model_3d_result_t untextured_model_translate_set(untextured_model_t* model_, uint16_t coordinate_id_, vec3f_t translate_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(model_, ret, MODEL_3D_INVALID_ARGUMENT);

    ret = model_3d_transform_tree_translate_set(model_->transform_tree, coordinate_id_, translate_);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_translate_set(%s) - model_3d_transform_tree_translate_set failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

model_3d_result_t untextured_model_rotation_set(untextured_model_t* model_, uint16_t coordinate_id_, vec3f_t rotation_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(model_, ret, MODEL_3D_INVALID_ARGUMENT);

    ret = model_3d_transform_tree_rotation_set(model_->transform_tree, coordinate_id_, rotation_);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_rotation_set(%s) - model_3d_transform_tree_rotation_set failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

model_3d_result_t untextured_model_world_matrix_get(const untextured_model_t* model_, uint16_t coordinate_id_, mat4x4f_t* out_matrix_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    mat4x4f_t tmp_matrix = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(model_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_matrix_, ret, MODEL_3D_INVALID_ARGUMENT);

    ret = model_3d_transform_tree_world_matrix_get(model_->transform_tree, coordinate_id_, &tmp_matrix);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("untextured_model_world_matrix_get(%s) - model_3d_transform_tree_world_matrix_get failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    *out_matrix_ = tmp_matrix;

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

// AI(Chat GPT) Generated.
bool untextured_model_is_valid(const untextured_model_t* model_) {

    if(NULL == model_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(model_)) {
        return false;
    }

    // Owned objects.
    if(NULL == model_->transform_tree ||
       NULL == model_->mesh_map) {
        return false;
    }

    // Ownership relation.
    if((const void*)model_ == (const void*)model_->transform_tree ||
       (const void*)model_ == (const void*)model_->mesh_map ||
       (const void*)model_->transform_tree == (const void*)model_->mesh_map) {
        return false;
    }

    // Child object validation.
    if(!model_3d_transform_tree_is_valid(model_->transform_tree) ||
       !untextured_model_mesh_map_is_valid(model_->mesh_map)) {
        return false;
    }

    return true;
}

// AI(Chat GPT) Generated.
bool model_description_is_valid(const model_description_t* descriptor_) {

    size_t tmp_size = 0;

    if(NULL == descriptor_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(descriptor_)) {
        return false;
    }

    // Counts.
    if(0 == descriptor_->coordinate_count ||
       UINT16_MAX < descriptor_->coordinate_count ||
       0 == descriptor_->mesh_count) {
        return false;
    }

    // Owned arrays.
    if(NULL == descriptor_->coordinate_descriptions ||
       NULL == descriptor_->mesh_descriptions) {
        return false;
    }

    // Ownership relation.
    if((const void*)descriptor_ ==
           (const void*)descriptor_->coordinate_descriptions ||
       (const void*)descriptor_ ==
           (const void*)descriptor_->mesh_descriptions ||
       (const void*)descriptor_->coordinate_descriptions ==
           (const void*)descriptor_->mesh_descriptions) {
        return false;
    }

    if(!general_allocator_ptr_is_allocated(
            descriptor_->coordinate_descriptions) ||
       !general_allocator_ptr_is_allocated(
            descriptor_->mesh_descriptions)) {
        return false;
    }

    // Array size overflow.
    if(!size_mul_checked(
            sizeof(coordinate_description_t),
            descriptor_->coordinate_count,
            &tmp_size) ||
       !size_mul_checked(
            sizeof(mesh_description_t),
            descriptor_->mesh_count,
            &tmp_size)) {
        return false;
    }

#if ENABLE_VALID_DEEP == 1

    // Coordinate descriptions.
    for(size_t i = 0; i != descriptor_->coordinate_count; ++i) {
        const coordinate_description_t* coordinate =
            &descriptor_->coordinate_descriptions[i];

        // Coordinate ID.
        if(0 == coordinate->coordinate_id ||
           descriptor_->coordinate_count < coordinate->coordinate_id) {
            return false;
        }

        // Owned string.
        if(NULL == coordinate->coordinate_name ||
           (const void*)coordinate->coordinate_name ==
               (const void*)descriptor_ ||
           (const void*)coordinate->coordinate_name ==
               (const void*)descriptor_->coordinate_descriptions ||
           (const void*)coordinate->coordinate_name ==
               (const void*)descriptor_->mesh_descriptions) {
            return false;
        }

        // Coordinate ID and string ownership uniqueness.
        for(size_t j = 0; j != i; ++j) {
            if(coordinate->coordinate_id ==
                   descriptor_->coordinate_descriptions[j].coordinate_id ||
               coordinate->coordinate_name ==
                   descriptor_->coordinate_descriptions[j].coordinate_name) {
                return false;
            }
        }

        if(!choco_string_is_valid(coordinate->coordinate_name) ||
        0 == choco_string_length(coordinate->coordinate_name)) {
            return false;
        }
    }

    // Mesh descriptions.
    for(size_t i = 0; i != descriptor_->mesh_count; ++i) {
        const mesh_description_t* mesh =
            &descriptor_->mesh_descriptions[i];

        // Coordinate ID.
        if(0 == mesh->coordinate_id ||
           descriptor_->coordinate_count < mesh->coordinate_id) {
            return false;
        }

        // Owned string.
        if(NULL == mesh->resource_name ||
           (const void*)mesh->resource_name ==
               (const void*)descriptor_ ||
           (const void*)mesh->resource_name ==
               (const void*)descriptor_->coordinate_descriptions ||
           (const void*)mesh->resource_name ==
               (const void*)descriptor_->mesh_descriptions) {
            return false;
        }

        // String ownership uniqueness.
        for(size_t j = 0; j != i; ++j) {
            if(mesh->resource_name ==
               descriptor_->mesh_descriptions[j].resource_name) {
                return false;
            }
        }

        for(size_t j = 0; j != descriptor_->coordinate_count; ++j) {
            if(mesh->resource_name ==
               descriptor_->coordinate_descriptions[j].coordinate_name) {
                return false;
            }
        }

        if(!choco_string_is_valid(mesh->resource_name) ||
           0 == choco_string_length(mesh->resource_name)) {
            return false;
        }
    }

#endif

    return true;
}

static model_3d_result_t model_descriptor_create(const model_3d_config_t* model_config_, model_description_t** out_descriptor_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    model_description_t* tmp_descriptor = NULL;

    size_t coordinate_descriptor_allocation_size = 0;
    size_t mesh_descriptor_allocation_size = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(model_config_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_descriptor_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_descriptor_, ret, MODEL_3D_BAD_OPERATION);
    if(!size_mul_checked(sizeof(coordinate_description_t), model_config_->coordinate_count, &coordinate_descriptor_allocation_size)) {
        ret = MODEL_3D_OVERFLOW;
        ERROR_MESSAGE("model_descriptor_create(%s) - Coordinate descriptor array size overflow.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(sizeof(mesh_description_t), model_config_->mesh_count, &mesh_descriptor_allocation_size)) {
        ret = MODEL_3D_OVERFLOW;
        ERROR_MESSAGE("model_descriptor_create(%s) - Mesh descriptor array size overflow.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Resource Allocation.
    ret_general_allocator = general_allocator_allocate(sizeof(model_description_t), GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_descriptor);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_descriptor_create(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_general_allocator = general_allocator_allocate(coordinate_descriptor_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_descriptor->coordinate_descriptions);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_descriptor_create(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_general_allocator = general_allocator_allocate(mesh_descriptor_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_descriptor->mesh_descriptions);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_descriptor_create(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    tmp_descriptor->coordinate_count = model_config_->coordinate_count;
    for(size_t i = 0; i != model_config_->coordinate_count; ++i) {
        tmp_descriptor->coordinate_descriptions[i].coordinate_id = model_config_->coordinates[i].coordinate_id;
        ret_choco_string = choco_string_create_from_c_string(model_config_->coordinate_names[i].coordinate_name, &tmp_descriptor->coordinate_descriptions[i].coordinate_name);
        if(CHOCO_STRING_SUCCESS != ret_choco_string) {
            ret = model_3d_result_convert_choco_string(ret_choco_string);
            ERROR_MESSAGE("model_descriptor_create(%s) - choco_string_create_from_c_string failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }
    }

    tmp_descriptor->mesh_count = model_config_->mesh_count;
    for(size_t i = 0; i != model_config_->mesh_count; ++i) {
        tmp_descriptor->mesh_descriptions[i].coordinate_id = model_config_->mesh_bindings[i].coordinate_id;
        ret_choco_string = choco_string_create_from_c_string(model_config_->mesh_bindings[i].mesh_resource_name, &tmp_descriptor->mesh_descriptions[i].resource_name);
        if(CHOCO_STRING_SUCCESS != ret_choco_string) {
            ret = model_3d_result_convert_choco_string(ret_choco_string);
            ERROR_MESSAGE("model_descriptor_create(%s) - choco_string_create_from_c_string failed.", model_3d_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_descriptor_ = tmp_descriptor;
    tmp_descriptor = NULL;

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_descriptor) {
        if(NULL != tmp_descriptor->coordinate_descriptions) {
            for(size_t i = 0; i != tmp_descriptor->coordinate_count; ++i) {
                if(NULL != tmp_descriptor->coordinate_descriptions[i].coordinate_name) {
                    choco_string_destroy(&tmp_descriptor->coordinate_descriptions[i].coordinate_name);
                }
            }
            general_allocator_free((void**)&tmp_descriptor->coordinate_descriptions, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
        }
        if(NULL != tmp_descriptor->mesh_descriptions) {
            for(size_t i = 0; i != tmp_descriptor->mesh_count; ++i) {
                if(NULL != tmp_descriptor->mesh_descriptions[i].resource_name) {
                    choco_string_destroy(&tmp_descriptor->mesh_descriptions[i].resource_name);
                }
            }
            general_allocator_free((void**)&tmp_descriptor->mesh_descriptions, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
        }
        general_allocator_free((void**)&tmp_descriptor, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    return ret;
}
