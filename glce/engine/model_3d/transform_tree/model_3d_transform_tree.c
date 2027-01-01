// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/model_3d/transform_tree/model_3d_transform_tree.h"

#include <stddef.h>
#include <stdint.h>

#include "config/build_config.h"

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/linmath.h"
#include "engine/base/intmath.h"
#include "engine/base/choco_math.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/model_3d/core/model_3d_types.h"
#include "engine/model_3d/core/model_3d_err_utils.h"

struct model_3d_transform_tree {
    size_t coordinate_count;
    model_3d_coordinate_t* coordinates;
};

static bool topology_is_valid(const model_3d_transform_tree_t* tree_);

// NOTE: Root Nodeは自動生成するため、coordinates_には含めない
// NOTE: coordinate_count_にはRoot Nodeを含まない数を指定する
model_3d_result_t model_3d_transform_tree_create(size_t coordinate_count_, const model_3d_coordinate_t* coordinates_, model_3d_transform_tree_t** out_tree_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    model_3d_transform_tree_t* tmp_tree = NULL;

    size_t node_array_allocation_size = 0;
    size_t tree_coordinate_count = 0;
    uint16_t tmp_id = 0;

    // Preconditions.
    // NOTE: coordinates_[i]のvalidationは実質is_finiteのみなので省略
    IF_ARG_NULL_GOTO_CLEANUP(coordinates_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_tree_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_tree_, ret, MODEL_3D_BAD_OPERATION);
    if(0 == coordinate_count_ || UINT16_MAX < coordinate_count_) {
        ret = MODEL_3D_INVALID_ARGUMENT;
        ERROR_MESSAGE("model_3d_transform_tree_create(%s) - Provided coordinate_count_ is not valid.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    // Root node確保のため+1
    if(!size_add_checked(coordinate_count_, 1, &tree_coordinate_count) || !size_mul_checked(sizeof(model_3d_coordinate_t), tree_coordinate_count, &node_array_allocation_size)) {
        ret = MODEL_3D_OVERFLOW;
        ERROR_MESSAGE("model_3d_transform_tree_create(%s) - Node array size overflow.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Resource Allocation.
    ret_general_allocator = general_allocator_allocate(sizeof(model_3d_transform_tree_t), GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_tree);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_3d_transform_tree_create(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    ret_general_allocator = general_allocator_allocate(node_array_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D, (void**)&tmp_tree->coordinates);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = model_3d_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("model_3d_transform_tree_create(%s) - general_allocator_allocate failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    tmp_tree->coordinate_count = tree_coordinate_count;
    tmp_tree->coordinates[0].coordinate_id = 0;
    tmp_tree->coordinates[0].parent_coordinate_id = 0;
    tmp_tree->coordinates[0].translate = vec3f_zero();
    tmp_tree->coordinates[0].rotation = vec3f_zero();
    for(size_t i = 0; i != coordinate_count_; ++i) {
        tmp_id = coordinates_[i].coordinate_id;
        if(0 == tmp_id || tree_coordinate_count <= tmp_id) {
            ret = MODEL_3D_INVALID_ARGUMENT;
            ERROR_MESSAGE("model_3d_transform_tree_create(%s) - Invalid coordinate id.", model_3d_result_to_str(ret));
            goto cleanup;
        }
        // 重複idを弾くため重複有無をチェック
        if(0 != tmp_tree->coordinates[tmp_id].coordinate_id) {
            ret = MODEL_3D_INVALID_ARGUMENT;
            ERROR_MESSAGE("model_3d_transform_tree_create(%s) - Coordinate ID duplicated.", model_3d_result_to_str(ret));
            goto cleanup;
        }

        tmp_tree->coordinates[tmp_id] = coordinates_[i];
    }

    if(!topology_is_valid(tmp_tree)) {
        ret = MODEL_3D_INVALID_ARGUMENT;
        ERROR_MESSAGE("model_3d_transform_tree_create(%s) - Invalid coordinate topology.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    // Output.
    *out_tree_ = tmp_tree;
    tmp_tree = NULL;

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_tree) {
        if(NULL != tmp_tree->coordinates) {
            general_allocator_free((void**)&tmp_tree->coordinates, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
        }
        general_allocator_free((void**)&tmp_tree, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    return ret;
}

void model_3d_transform_tree_destroy(model_3d_transform_tree_t** tree_) {
    if(NULL == tree_ || NULL == *tree_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!model_3d_transform_tree_is_valid(*tree_)) {
        ERROR_MESSAGE("model_3d_transform_tree_destroy(%s) - Precondition validation failed for tree_.", model_3d_result_to_str(MODEL_3D_DATA_CORRUPTED));
        return;
    }
#endif
    general_allocator_free((void**)&(*tree_)->coordinates, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    general_allocator_free((void**)tree_, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
}

model_3d_result_t model_3d_transform_tree_clone(const model_3d_transform_tree_t* src_, model_3d_transform_tree_t** out_tree_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    model_3d_transform_tree_t* tmp_tree = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(src_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_tree_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_tree_, ret, MODEL_3D_BAD_OPERATION);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!model_3d_transform_tree_is_valid(src_)) {
        ret = MODEL_3D_DATA_CORRUPTED;
        ERROR_MESSAGE("model_3d_transform_tree_clone(%s) - Precondition validation failed for src_.", model_3d_result_to_str(ret));
        goto cleanup;
    }
#endif

    // create側でRoot Nodeを自動生成するため含めない
    ret = model_3d_transform_tree_create(src_->coordinate_count - 1, &src_->coordinates[1], &tmp_tree);
    if(MODEL_3D_SUCCESS != ret) {
        ERROR_MESSAGE("model_3d_transform_tree_clone(%s) - model_3d_transform_tree_create failed.", model_3d_result_to_str(ret));
        goto cleanup;
    }
    tmp_tree->coordinates[0] = src_->coordinates[0];

    // Output.
    *out_tree_ = tmp_tree;
    tmp_tree = NULL;

    ret = MODEL_3D_SUCCESS;

cleanup:
    if(MODEL_3D_DATA_CORRUPTED == ret || MODEL_3D_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_tree) {
        general_allocator_free((void**)&tmp_tree->coordinates, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
        general_allocator_free((void**)&tmp_tree, GENERAL_ALLOCATOR_MEMORY_TAG_MODEL_3D);
    }
    return ret;
}

model_3d_result_t model_3d_transform_tree_translate_set(model_3d_transform_tree_t* tree_, uint16_t coordinate_id_, vec3f_t translate_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(tree_, ret, MODEL_3D_INVALID_ARGUMENT);
    if(tree_->coordinate_count <= coordinate_id_) {
        ret = MODEL_3D_INVALID_ARGUMENT;
        ERROR_MESSAGE("model_3d_transform_tree_translate_set(%s) - Provided coordinate_id_ is not valid.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    tree_->coordinates[coordinate_id_].translate = translate_;

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

model_3d_result_t model_3d_transform_tree_rotation_set(model_3d_transform_tree_t* tree_, uint16_t coordinate_id_, vec3f_t rotation_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(tree_, ret, MODEL_3D_INVALID_ARGUMENT);
    if(tree_->coordinate_count <= coordinate_id_) {
        ret = MODEL_3D_INVALID_ARGUMENT;
        ERROR_MESSAGE("model_3d_transform_tree_rotation_set(%s) - Provided coordinate_id_ is not valid.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    tree_->coordinates[coordinate_id_].rotation = rotation_;

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

model_3d_result_t model_3d_transform_tree_world_matrix_get(const model_3d_transform_tree_t* tree_, uint16_t coordinate_id_, mat4x4f_t* out_matrix_) {
    model_3d_result_t ret = MODEL_3D_INVALID_ARGUMENT;

    mat4x4f_t tmp_local = { 0 };
    mat4x4f_t tmp_matrix = { 0 };
    mat4x4f_t tmp_rot_matrix = { 0 };
    mat4x4f_t tmp_translate_matrix = { 0 };

    bool complete = false;
    uint16_t current_id = 0;
    vec3f_t tmp_rot = { 0 };
    vec3f_t tmp_translate = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(tree_, ret, MODEL_3D_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_matrix_, ret, MODEL_3D_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!model_3d_transform_tree_is_valid(tree_)) {
        ret = MODEL_3D_DATA_CORRUPTED;
        ERROR_MESSAGE("model_3d_transform_tree_world_matrix_get(%s) - Precondition validation failed for tree_.", model_3d_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(tree_->coordinate_count <= coordinate_id_) {
        ret = MODEL_3D_INVALID_ARGUMENT;
        ERROR_MESSAGE("model_3d_transform_tree_world_matrix_get(%s) - Provided coordinate_id_ is not valid.", model_3d_result_to_str(ret));
        goto cleanup;
    }

    mat4f_identity(&tmp_matrix);
    current_id = tree_->coordinates[coordinate_id_].coordinate_id;
    while(!complete) {
        tmp_rot = tree_->coordinates[current_id].rotation;
        tmp_translate = tree_->coordinates[current_id].translate;
        mat4f_rot_xyz(float_deg_to_rad(tmp_rot.elem[0]), float_deg_to_rad(tmp_rot.elem[1]), float_deg_to_rad(tmp_rot.elem[2]), &tmp_rot_matrix);
        mat4f_translation(tmp_translate, &tmp_translate_matrix);
        mat4f_mul(&tmp_translate_matrix, &tmp_rot_matrix, &tmp_local);
        mat4f_mul(&tmp_local, &tmp_matrix, &tmp_matrix);

        if(0 == current_id) {
            complete = true;
        } else {
            current_id = tree_->coordinates[current_id].parent_coordinate_id;
        }
    }

    *out_matrix_ = tmp_matrix;

    ret = MODEL_3D_SUCCESS;

cleanup:
    return ret;
}

// AI(Chat GPT) Generated.
bool model_3d_transform_tree_is_valid(const model_3d_transform_tree_t* tree_) {

    size_t tmp_size = 0;

    if(NULL == tree_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(tree_)) {
        return false;
    }

    // Coordinate count.
    if(tree_->coordinate_count < 2 ||
       UINT16_MAX < tree_->coordinate_count - 1) {
        return false;
    }

    // Owned storage.
    if(NULL == tree_->coordinates ||
       (const void*)tree_ == (const void*)tree_->coordinates) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(tree_->coordinates)) {
        return false;
    }
    if(!size_mul_checked(
            sizeof(model_3d_coordinate_t),
            tree_->coordinate_count,
            &tmp_size)) {
        return false;
    }

#if ENABLE_VALID_DEEP == 1
    if(!topology_is_valid(tree_)) {
        return false;
    }
#endif

    return true;
}

// AI(Chat GPT) Generated.
static bool topology_is_valid(const model_3d_transform_tree_t* tree_) {

    const size_t coordinate_count = tree_->coordinate_count;

    // Root.
    if(0 != tree_->coordinates[0].coordinate_id ||
       0 != tree_->coordinates[0].parent_coordinate_id) {
        return false;
    }

    // ID / Parent ID.
    for(size_t i = 1; i != coordinate_count; ++i) {
        if(i != tree_->coordinates[i].coordinate_id ||
           coordinate_count <= tree_->coordinates[i].parent_coordinate_id) {
            return false;
        }
    }

    // All coordinates must reach Root.
    for(size_t i = 1; i != coordinate_count; ++i) {
        size_t current_id = i;
        size_t traversed_count = 0;

        while(0 != current_id) {
            if(coordinate_count - 1 <= traversed_count) {
                return false;
            }

            current_id =
                tree_->coordinates[current_id].parent_coordinate_id;
            traversed_count++;
        }
    }

    return true;
}
