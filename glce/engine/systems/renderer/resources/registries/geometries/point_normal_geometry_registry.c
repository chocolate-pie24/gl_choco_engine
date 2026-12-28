// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/registries/geometries/point_normal_geometry_registry.h"

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"
#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/core/geometry_primitive/aabb_3d.h"

#include "engine/containers/choco_string.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/resources/geometries/point_normal_geometry.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_err_utils.h"

/*
 * Module Internal Contract
 *
 * Resource Identity:
 * - Geometry IDはEntry配列のindexに対応する。
 * - IDとEntryの対応を管理する独立したmappingは持たない。
 * - 解放済みEntryのindexは、後の新規登録で再利用できる。
 *
 * Entry State:
 * - Entryの正常なstable stateはEmpty StateとRegistered Stateである。
 * - Empty Stateでは、所有ResourceとVBO Allocation Descriptorが
 *   空状態であり、Reference Countは0となる。
 * - Registered Stateでは、Resource Name、CPU Geometry、
 *   VBO Allocation Descriptorを一組のResourceとして保持し、
 *   Reference Countは1以上となる。
 * - Entryは正常なstate transitionの途中を除き、
 *   Empty StateまたはRegistered Stateのいずれかを満たす。
 * - 両Stateの構造的条件は各State Predicateが判定し、
 *   canonical validityはregistry_entry_is_valid()が判定する。
 *
 * Reference Count:
 * - 新規登録によってEmpty StateからRegistered Stateへ遷移し、
 *   Reference Countを1に初期化する。
 * - 既存ResourceのAcquireではReference Countのみを増加させる。
 * - Release後もReference Countが残る場合、Resourceを維持する。
 * - 最後の利用権の返却では所有Resourceを解放し、
 *   EntryをEmpty Stateへ戻す。
 * - Registry全体のdeinitializeではReference Countを消費せず、
 *   各登録Resourceを一度だけ解放する。
 *
 * Initialization:
 * - Subsystem Allocatorが返すzero-initialized storageを使用する。
 * - これにより、生成直後の全EntryはEmpty Stateとなる。
 *
 * AI支援:
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */

// ============================================================
// Private Type Definitions
// ============================================================
/*
 * Point Normal Geometryの登録情報を保持するEntry。
 *
 * - resource_nameはRegistryが所有するResource Nameを指す。
 * - cpu_resourceはRegistryが所有するCPU Geometryを指す。
 * - allocation_descriptorは対応するVBO Allocationの
 *   Descriptorを値として保持する。
 * - reference_countは、このEntryのResourceに対して
 *   保持されている利用権の数を表す。
 * - Empty Stateではreference_countは0となる。
 * - Registered Stateではreference_countは1以上となる。
 * - 各Stateの構造的成立条件およびcanonical validityは、
 *   対応するState PredicateとValidatorが定義する。
 */
typedef struct registry_entry {
    choco_string_t* resource_name;
    point_normal_geometry_t* geometry;
    uint16_t reference_count;
} registry_entry_t;

/*
 * Point Normal Geometryの登録状態を管理するRegistry本体。
 *
 * - max_geometry_countはEntry配列の容量を表す。
 * - entriesはGeometry IDによって直接参照するEntry配列である。
 * - 正常な利用可能状態では、max_geometry_countは
 *   1以上UINT16_MAX以下、entriesはNULL以外となる。
 * - deinitializeが正常に完了するとmax_geometry_countが0となり、
 *   Registryのlogical lifetimeが終了する。
 */
struct point_normal_geometry_registry {
    size_t max_geometry_count;          /**< レジストリに登録可能な最大ジオメトリ数(0は許可しない. 単色ライティング描画を使用しなくても1以上にする) */
    registry_entry_t* entries;
};

// ============================================================
// Private Function Declarations
// ============================================================
// Lifecycle
static resource_registry_result_t registry_entry_deinitialize(registry_entry_t* entry_, gpu_buffer_manager_t* vbo_manager_);

// State Queries
static bool geometry_id_is_in_range(const point_normal_geometry_registry_t* registry_, uint16_t geometry_id_);
static bool registry_entry_is_empty(const registry_entry_t* entry_);
static bool registry_entry_is_registered(const registry_entry_t* entry_);

// Validation
static bool registry_entry_is_valid(const registry_entry_t* entry_);

// Lookup
static bool find_by_name(const point_normal_geometry_registry_t* registry_, const char* name_, size_t* out_index_);

// ============================================================
// Public API
// ============================================================

resource_registry_result_t point_normal_geometry_registry_create(size_t max_geometry_count_, subsystem_allocator_t* allocator_, point_normal_geometry_registry_t** out_registry_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;

    point_normal_geometry_registry_t* tmp_registry = NULL;
    registry_entry_t* tmp_entry_array = NULL;

    size_t entry_array_size = 0;
    subsystem_allocator_rollback_point_t rollback_point = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_registry_, ret, RESOURCE_REGISTRY_BAD_OPERATION);
    if(0 == max_geometry_count_ || UINT16_MAX < max_geometry_count_) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_registry_create(%s) - Provided max_geometry_count_ is not valid.", resource_registry_result_to_str(RESOURCE_REGISTRY_INVALID_ARGUMENT));
        goto cleanup;
    }
    if(!size_mul_checked(max_geometry_count_, sizeof(registry_entry_t), &entry_array_size)) {
        ret = RESOURCE_REGISTRY_OVERFLOW;
        ERROR_MESSAGE("point_normal_geometry_registry_create(%s) - overflow.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    ret_subsystem_allocator = subsystem_allocator_rollback_point_get(allocator_, &rollback_point);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("point_normal_geometry_registry_create(%s) - subsystem_allocator_rollback_point_get failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // geometry_registry_tメモリ確保
    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(point_normal_geometry_registry_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_registry);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("point_normal_geometry_registry_create(%s) - Failed to allocate registry instance. target=point_normal_geometry_registry_t, bytes=%zu, max_geometry_count=%zu", resource_registry_result_to_str(ret), sizeof(point_normal_geometry_registry_t), max_geometry_count_);
        goto cleanup;
    }

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, entry_array_size, SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_entry_array);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("point_normal_geometry_registry_create(%s) - allocation failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    tmp_registry->max_geometry_count = max_geometry_count_;
    tmp_registry->entries = tmp_entry_array;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_registry_is_valid(tmp_registry)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_create(%s) - Result validation failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_registry_ = tmp_registry;
    tmp_registry = NULL;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    if(RESOURCE_REGISTRY_DATA_CORRUPTED != ret && NULL != tmp_registry) {
        ret_subsystem_allocator = subsystem_allocator_rollback(allocator_, &rollback_point);
        if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
            ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
            ERROR_MESSAGE("point_normal_geometry_registry_create(%s) - subsystem_allocator rollback failed.", resource_registry_result_to_str(ret));
            goto cleanup;
        }
    }
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_deinitialize(point_normal_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_deinitialize(%s) - point_normal_geometry_registry_t internal state is corrupted.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    for(size_t i = 0; i != registry_->max_geometry_count; ++i) {
        if(!registry_entry_is_empty(&registry_->entries[i])) {
            ret = registry_entry_deinitialize(&registry_->entries[i], vbo_manager_);
            if(RESOURCE_REGISTRY_SUCCESS != ret) {
                ERROR_MESSAGE("point_normal_geometry_registry_deinitialize(%s) - registry_entry_deinitialize failed.", resource_registry_result_to_str(ret));
                goto cleanup;
            }
        }
    }
    registry_->max_geometry_count = 0;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_exists(point_normal_geometry_registry_t* registry_, const char* resource_name_, bool* out_exists_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    size_t tmp_id = 0;
    bool exists = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if('\0' == resource_name_[0]) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_registry_exists(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_exists(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    exists = find_by_name(registry_, resource_name_, &tmp_id);
    *out_exists_ = exists;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_exists_by_id(point_normal_geometry_registry_t* registry_, uint16_t geometry_id_, bool* out_exists_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    bool exists = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_exists_by_id(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    if(!geometry_id_is_in_range(registry_, geometry_id_)) {
        exists = false;
    } else if(registry_entry_is_registered(&registry_->entries[geometry_id_])) {
        exists = true;
    } else {
        exists = false;
    }

    *out_exists_ = exists;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_draw_range_get(const point_normal_geometry_registry_t* registry_, uint16_t geometry_id_, draw_range_t* out_draw_range_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;

    draw_range_t tmp_draw_range = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_draw_range_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if(!geometry_id_is_in_range(registry_, geometry_id_)) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_draw_range_get(%s) - provided geometry_id_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!registry_entry_is_registered(&registry_->entries[geometry_id_])) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_draw_range_get(%s) - Provided geometry_id_ is not registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    ret_geometry = point_normal_geometry_draw_range_get(registry_->entries[geometry_id_].geometry, &tmp_draw_range);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = resource_registry_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("point_normal_geometry_registry_draw_range_get(%s) - point_normal_geometry_draw_range_get failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    *out_draw_range_ = tmp_draw_range;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_local_aabb_get(const point_normal_geometry_registry_t* registry_, uint16_t geometry_id_, aabb_3d_t* out_aabb_3d_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;

    aabb_3d_t tmp_aabb = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_3d_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if(!geometry_id_is_in_range(registry_, geometry_id_)) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_local_aabb_get(%s) - provided geometry_id_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!registry_entry_is_registered(&registry_->entries[geometry_id_])) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_local_aabb_get(%s) - Provided geometry_id_ is not registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    ret_geometry = point_normal_geometry_local_aabb_get(registry_->entries[geometry_id_].geometry, &tmp_aabb);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = resource_registry_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("point_normal_geometry_registry_local_aabb_get(%s) - point_normal_geometry_local_aabb_get failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_3d_ = tmp_aabb;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_resource_name_get(const point_normal_geometry_registry_t* registry_, uint16_t geometry_id_, const char** out_resource_name_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_resource_name_, ret, RESOURCE_REGISTRY_BAD_OPERATION);
    if(!geometry_id_is_in_range(registry_, geometry_id_)) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_resource_name_get(%s) - provided geometry_id_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!registry_entry_is_registered(&registry_->entries[geometry_id_])) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_resource_name_get(%s) - Provided geometry_id_ is not registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    *out_resource_name_ = choco_string_c_str(registry_->entries[geometry_id_].resource_name);

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_acquire(point_normal_geometry_registry_t* registry_, const char* resource_name_, uint16_t* out_geometry_id_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    size_t tmp_index = 0;
    uint16_t tmp_geometry_id = 0;
    uint16_t tmp_reference_count = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if('\0' == resource_name_[0]) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_registry_acquire(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_acquire(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!find_by_name(registry_, resource_name_, &tmp_index)) {   // リソースの登録状態確認
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_acquire(%s) - Provided resource name is not registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_to_u16_checked(tmp_index, &tmp_geometry_id)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_acquire(%s) - Resource registry is corrupted.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!u16_add_checked(registry_->entries[tmp_index].reference_count, 1, &tmp_reference_count)) {
        ret = RESOURCE_REGISTRY_LIMIT_EXCEEDED;
        ERROR_MESSAGE("point_normal_geometry_registry_acquire(%s) - Reference count overflow.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    registry_->entries[tmp_index].reference_count = tmp_reference_count;
    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_register(point_normal_geometry_registry_t* registry_, const char* resource_name_, point_normal_geometry_t** geometry_, uint16_t* out_geometry_id_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    size_t tmp_index = 0;
    bool found_free_slot = false;
    choco_string_t* tmp_name = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*geometry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if('\0' == resource_name_[0]) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_registry_register(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_register(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!point_normal_geometry_is_valid(*geometry_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_registry_register(%s) - provided *geometry_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(find_by_name(registry_, resource_name_, &tmp_index)) {   // リソースの重複チェック
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_register(%s) - provided resource name is already registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Preflight.
    for(size_t i = 0; i != registry_->max_geometry_count; ++i) {
        if(registry_entry_is_empty(&registry_->entries[i])) {
            found_free_slot = true;
            tmp_index = i;
            break;
        }
    }
    if(!found_free_slot) {
        ret = RESOURCE_REGISTRY_LIMIT_EXCEEDED;
        ERROR_MESSAGE("point_normal_geometry_registry_register(%s) - free slot not found.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // リソース名称生成
    ret_choco_string = choco_string_create_from_c_string(resource_name_, &tmp_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_registry_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("point_normal_geometry_registry_register(%s) - choco_string_create_from_c_string failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Commit.
    // entry登録, 所有権移動commit(allocation_descriptorはスタック領域にメモリ確保されたローカル変数の場合があるため値コピー)
    registry_->entries[tmp_index].geometry = *geometry_;
    registry_->entries[tmp_index].resource_name = tmp_name;
    registry_->entries[tmp_index].reference_count = 1;

    // Postconditions.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_register(%s) - Postcondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *out_geometry_id_ = (uint16_t)tmp_index;
    tmp_name = NULL;
    *geometry_ = NULL;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    if(RESOURCE_REGISTRY_DATA_CORRUPTED != ret) {
        if(NULL != tmp_name) {
            choco_string_destroy(&tmp_name);
        }
    }
    return ret;
}

resource_registry_result_t point_normal_geometry_registry_release(point_normal_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_, uint16_t geometry_id_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    // releaseはregistryの中身を変化させるため、念のため全体をvalidationする。
    // ただ、releaseは単一entryのみの変更であるため、パフォーマンスに問題が出る場合はvalidationの範囲を狭めてもよい
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_registry_release(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!geometry_id_is_in_range(registry_, geometry_id_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_registry_release(%s) - Provided geometry_id_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!registry_entry_is_registered(&registry_->entries[geometry_id_])) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_registry_release(%s) - provided geometry_id_ entry is empty.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Commit.
    if(1 == registry_->entries[geometry_id_].reference_count) {
        ret = registry_entry_deinitialize(&registry_->entries[geometry_id_], vbo_manager_);
        if(RESOURCE_REGISTRY_SUCCESS != ret) {
            ERROR_MESSAGE("point_normal_geometry_registry_release(%s) - registry_entry_deinitialize failed.", resource_registry_result_to_str(ret));
            goto cleanup;
        }
    } else {
        registry_->entries[geometry_id_].reference_count--;
    }

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

bool point_normal_geometry_registry_is_valid(const point_normal_geometry_registry_t* registry_) {
    if(NULL == registry_) {
        return false;
    }
    if(0 == registry_->max_geometry_count || UINT16_MAX < registry_->max_geometry_count) {
        return false;
    }
    if(NULL == registry_->entries) {
        return false;
    }
    for(size_t i = 0; i != registry_->max_geometry_count; ++i) {
        if(!registry_entry_is_valid(&registry_->entries[i])) {
            return false;
        }
    }
    return true;
}

// ============================================================
// Lifecycle
// ============================================================
static resource_registry_result_t registry_entry_deinitialize(registry_entry_t* entry_, gpu_buffer_manager_t* vbo_manager_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(entry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);

    ret_geometry = point_normal_geometry_destroy(vbo_manager_, &entry_->geometry);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = resource_registry_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("registry_entry_deinitialize(%s) - point_normal_geometry_destroy failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    choco_string_destroy(&entry_->resource_name);
    entry_->reference_count = 0;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

// ============================================================
// State Queries
// ============================================================
static bool geometry_id_is_in_range(const point_normal_geometry_registry_t* registry_, uint16_t geometry_id_) {
    if(NULL == registry_) {
        return false;
    }
    if(registry_->max_geometry_count <= (size_t)geometry_id_) {
        return false;
    }
    return true;
}

static bool registry_entry_is_empty(const registry_entry_t* entry_) {
    if(NULL == entry_) {
        return false;
    }
    if(NULL != entry_->resource_name || NULL != entry_->geometry) {
        return false;
    }
    if(0 != entry_->reference_count) {
        return false;
    }
    return true;
}

static bool registry_entry_is_registered(const registry_entry_t* entry_) {
    if(NULL == entry_) {
        return false;
    }
    if(NULL == entry_->resource_name || NULL == entry_->geometry) {
        return false;
    }
    if(0 == entry_->reference_count) {
        return false;
    }
    return true;
}

// ============================================================
// Validation
// ============================================================
static bool registry_entry_is_valid(const registry_entry_t* entry_) {
    if(NULL == entry_) {
        return false;
    }

    // Empty State.
    if(registry_entry_is_empty(entry_)) {
        return true;
    }
    if(!registry_entry_is_registered(entry_)) {
        return false;
    }

    // Registered State.
    if(NULL == entry_->resource_name || NULL == entry_->geometry) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(entry_->resource_name)) {
        return false;
    }
    if(!point_normal_geometry_is_valid(entry_->geometry)) {
        return false;
    }
    if(!choco_string_is_valid(entry_->resource_name)) {
        return false;
    }
    if(0 == choco_string_length(entry_->resource_name)) {
        return false;
    }

    return true;
}

// ============================================================
// Lookup
// ============================================================
static bool find_by_name(const point_normal_geometry_registry_t* registry_, const char* name_, size_t* out_index_) {
    size_t tmp_slot = 0;
    bool found = false;

    if(NULL == name_ || NULL == registry_ || NULL == out_index_) {
        return false;
    }

    for(size_t i = 0; i != registry_->max_geometry_count; ++i) {
        if(registry_entry_is_registered(&registry_->entries[i]) && choco_string_is_equal(choco_string_c_str(registry_->entries[i].resource_name), name_)) {
            tmp_slot = i;
            found = true;
            break;
        }
    }
    if(found) {
        *out_index_ = tmp_slot;
    }
    return found;
}
