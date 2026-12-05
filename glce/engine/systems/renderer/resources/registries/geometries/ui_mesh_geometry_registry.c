// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/registries/geometries/ui_mesh_geometry_registry.h"

#include <stdint.h>
#include <stddef.h>
#include <string.h> // for memset
#include <stdbool.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"
#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/containers/choco_string.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"
#include "engine/systems/renderer/resources/geometries/ui_mesh_geometry.h"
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
 * Resource Ownership:
 * - RegistryはResource NameとCPU Geometryを所有する。
 * - 対応するVBO Allocationの解放責務を持つ。
 * - GPU Buffer Manager本体は所有せず、解放操作時にborrowする。
 * - VBO Allocationの解放にはvbo_manager_free()を使用する。
 * - CPU GeometryとResource Nameの解放には、それぞれの
 *   Resource Moduleが提供するdestroy APIを使用する。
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
 * UI Mesh Geometryの登録情報を保持するEntry。
 *
 * - resource_nameはRegistryが所有するResource Nameを指す。
 * - cpu_resourceはRegistryが所有するCPU Geometryを指す。
 * - vbo_rangeは対応するVBO AllocationのDescriptorを値として保持する。
 * - ebo_rangeは対応するEBO AllocationのDescriptorを値として保持する。
 * - reference_countは、このEntryのResourceに対して
 *   保持されている利用権の数を表す。
 * - Empty Stateではreference_countは0となる。
 * - Registered Stateではreference_countは1以上となる。
 * - 各Stateの構造的成立条件およびcanonical validityは、
 *   対応するState PredicateとValidatorが定義する。
 */
typedef struct registry_entry {
    choco_string_t* resource_name;
    ui_mesh_geometry_t* cpu_resource;
    gpu_buffer_range_t vbo_range;
    gpu_buffer_range_t ebo_range;
    uint16_t reference_count;
} registry_entry_t;

/*
 * UI Mesh Geometryの登録状態を管理するRegistry本体。
 *
 * - max_geometry_countはEntry配列の容量を表す。
 * - entriesはGeometry IDによって直接参照するEntry配列である。
 * - 正常な利用可能状態では、max_geometry_countは
 *   1以上UINT16_MAX以下、entriesはNULL以外となる。
 * - Registryの利用期間中、Entry配列のstorageは変更しない。
 * - deinitializeが正常に完了するとmax_geometry_countが0となり、
 *   Registryのlogical lifetimeが終了する。
 */
struct ui_mesh_geometry_registry {
    size_t max_geometry_count;
    registry_entry_t* entries;
};

// ============================================================
// Private Function Declarations
// ============================================================
// Lifecycle
static resource_registry_result_t registry_entry_deinitialize(registry_entry_t* entry_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_);

// State Queries
static bool geometry_id_is_in_range(const ui_mesh_geometry_registry_t* registry_, uint16_t geometry_id_);
static bool registry_entry_is_empty(const registry_entry_t* entry_);
static bool registry_entry_is_registered(const registry_entry_t* entry_);

// Validation
static bool registry_entry_is_valid(const registry_entry_t* entry_);

// Lookup
static bool find_by_name(const ui_mesh_geometry_registry_t* registry_, const char* name_, size_t* out_index_);

// ============================================================
// Public API
// ============================================================
/*
 * API-specific Validation Policy
 *
 * Preconditions:
 * - allocator_とout_registry_のNULL、および*out_registry_の
 *   NULL初期化状態を検査する。
 * - 最大登録数をuint16_tのID表現範囲に収め、
 *   Entry配列のsize計算でoverflowが発生しないことを確認する。
 * - allocator_の内部整合性とallocationの成立条件は、
 *   Subsystem Allocator側のAPI contractとvalidationに委ねる。
 *
 * Result Validation:
 * - DEBUG / TESTでは、構築したRegistry全体をcanonical validationし、
 *   全EntryがReference Count = 0のEmpty Stateであることを確認する。
 * - RELEASEでは、zero-initialized storageと構築処理のcontractを
 *   信頼し、canonical validationを省略する。
 *
 * Failure:
 * - 回復可能な構築失敗ではAllocatorをrollbackし、
 *   構築前のallocation stateを復元する。
 * - DATA_CORRUPTEDでは、内部状態の安全性を信頼できないため、
 *   rollbackを行わない。
 *
 * Postconditions:
 * - Result validation済みのRegistryをOutputするだけであり、
 *   Output後にRegistryのsemantic stateを変更しないため、
 *   同じcanonical validationを繰り返さない。
 */
resource_registry_result_t ui_mesh_geometry_registry_create(size_t max_geometry_count_, subsystem_allocator_t* allocator_, ui_mesh_geometry_registry_t** out_registry_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;

    ui_mesh_geometry_registry_t* tmp_registry = NULL;
    registry_entry_t* tmp_entry_array = NULL;

    size_t entry_array_size = 0;
    subsystem_allocator_rollback_point_t rollback_point = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_registry_, ret, RESOURCE_REGISTRY_BAD_OPERATION);
    if(0 == max_geometry_count_ || UINT16_MAX < max_geometry_count_) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_registry_create(%s) - Provided max_geometry_count_ is not valid.", resource_registry_result_to_str(RESOURCE_REGISTRY_INVALID_ARGUMENT));
        goto cleanup;
    }
    if(!size_mul_checked(max_geometry_count_, sizeof(registry_entry_t), &entry_array_size)) {
        ret = RESOURCE_REGISTRY_OVERFLOW;
        ERROR_MESSAGE("ui_mesh_geometry_registry_create(%s) - overflow.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    ret_subsystem_allocator = subsystem_allocator_rollback_point_get(allocator_, &rollback_point);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("ui_mesh_geometry_registry_create(%s) - subsystem_allocator_rollback_point_get failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // geometry_registry_tメモリ確保
    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(ui_mesh_geometry_registry_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_registry);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("ui_mesh_geometry_registry_create(%s) - Failed to allocate registry instance. target=ui_mesh_geometry_registry_t, bytes=%zu, max_geometry_count=%zu", resource_registry_result_to_str(ret), sizeof(ui_mesh_geometry_registry_t), max_geometry_count_);
        goto cleanup;
    }

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, entry_array_size, SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_entry_array);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("ui_mesh_geometry_registry_create(%s) - allocation failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    tmp_registry->max_geometry_count = max_geometry_count_;
    tmp_registry->entries = tmp_entry_array;

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_registry_is_valid(tmp_registry)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_registry_create(%s) - Result validation failed.", resource_registry_result_to_str(ret));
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
            ERROR_MESSAGE("ui_mesh_geometry_registry_create(%s) - subsystem_allocator rollback failed.", resource_registry_result_to_str(ret));
            goto cleanup;
        }
    }
    return ret;
}

void ui_mesh_geometry_registry_deinitialize(ui_mesh_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_) {
    if(NULL == registry_ || NULL == vbo_manager_ || NULL == ebo_manager_) {
        ERROR_MESSAGE("ui_mesh_geometry_registry_deinitialize(%s) - provided registry_, vbo_manager_ or ebo_manager_ is NULL.", resource_registry_result_to_str(RESOURCE_REGISTRY_INVALID_ARGUMENT));
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_registry_is_valid(registry_)) {
        ERROR_MESSAGE("ui_mesh_geometry_registry_deinitialize(%s) - ui_mesh_geometry_registry_t internal state is corrupted.", resource_registry_result_to_str(RESOURCE_REGISTRY_DATA_CORRUPTED));
        return;
    }
#endif
    for(size_t i = 0; i != registry_->max_geometry_count; ++i) {
        if(!registry_entry_is_empty(&registry_->entries[i])) {
            if(RESOURCE_REGISTRY_SUCCESS != registry_entry_deinitialize(&registry_->entries[i], vbo_manager_, ebo_manager_)) {
                ERROR_MESSAGE("ui_mesh_geometry_registry_deinitialize(%s) - registry_entry_deinitialize failed.", resource_registry_result_to_str(RESOURCE_REGISTRY_DATA_CORRUPTED));
                return;
            }
        }
    }
    registry_->max_geometry_count = 0;
}

resource_registry_result_t ui_mesh_geometry_registry_exists(const ui_mesh_geometry_registry_t* registry_, const char* resource_name_, bool* out_exists_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    size_t tmp_id = 0;
    bool exists = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if('\0' == resource_name_[0]) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_registry_exists(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_registry_exists(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    exists = find_by_name(registry_, resource_name_, &tmp_id);
    *out_exists_ = exists;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

const ui_mesh_geometry_t* ui_mesh_geometry_registry_geometry_get(const ui_mesh_geometry_registry_t* registry_, uint16_t geometry_id_) {
    if(NULL == registry_) {
        ERROR_MESSAGE("ui_mesh_geometry_registry_geometry_get(%s) - provided registry_ is not valid.", resource_registry_result_to_str(RESOURCE_REGISTRY_INVALID_ARGUMENT));
        return NULL;
    }
    if(!geometry_id_is_in_range(registry_, geometry_id_)) {
        ERROR_MESSAGE("ui_mesh_geometry_registry_geometry_get(%s) - provided geometry_id_ is not valid.", resource_registry_result_to_str(RESOURCE_REGISTRY_BAD_OPERATION));
        return NULL;
    }
    if(!registry_entry_is_registered(&registry_->entries[geometry_id_])) {
        ERROR_MESSAGE("ui_mesh_geometry_registry_geometry_get(%s) - provided geometry_id_ is not registered.", resource_registry_result_to_str(RESOURCE_REGISTRY_BAD_OPERATION));
        return NULL;
    }

    return registry_->entries[geometry_id_].cpu_resource;
}

resource_registry_result_t ui_mesh_geometry_registry_draw_range_get(const ui_mesh_geometry_registry_t* registry_, uint16_t geometry_id_, draw_range_t* out_vertex_range_, draw_range_t* out_index_range_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertex_range_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_index_range_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if(!geometry_id_is_in_range(registry_, geometry_id_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_registry_draw_range_get(%s) - Provided geometry_id_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!registry_entry_is_registered(&registry_->entries[geometry_id_])) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("ui_mesh_geometry_registry_draw_range_get(%s) - Provided geometry_id is not registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    *out_vertex_range_ = registry_->entries[geometry_id_].vbo_range.draw_range;
    *out_index_range_ = registry_->entries[geometry_id_].ebo_range.draw_range;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t ui_mesh_geometry_registry_acquire(ui_mesh_geometry_registry_t* registry_, const char* resource_name_, uint16_t* out_geometry_id_) {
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
        ERROR_MESSAGE("ui_mesh_geometry_registry_acquire(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_registry_acquire(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!find_by_name(registry_, resource_name_, &tmp_index)) {   // リソースの登録状態確認
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("ui_mesh_geometry_registry_acquire(%s) - Provided resource name is not registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_to_u16_checked(tmp_index, &tmp_geometry_id)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_registry_acquire(%s) - Resource registry is corrupted.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!u16_add_checked(registry_->entries[tmp_index].reference_count, 1, &tmp_reference_count)) {
        ret = RESOURCE_REGISTRY_LIMIT_EXCEEDED;
        ERROR_MESSAGE("ui_mesh_geometry_registry_acquire(%s) - Reference count overflow.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    registry_->entries[tmp_index].reference_count = tmp_reference_count;
    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t ui_mesh_geometry_registry_register(ui_mesh_geometry_registry_t* registry_, const char* resource_name_, ui_mesh_geometry_t** geometry_, gpu_buffer_range_t* vertex_range_, gpu_buffer_range_t* index_range_, uint16_t* out_geometry_id_) {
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
    IF_ARG_NULL_GOTO_CLEANUP(vertex_range_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(index_range_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if('\0' == resource_name_[0]) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!ui_mesh_geometry_is_valid(*geometry_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - provided *geometry_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!gpu_buffer_range_is_valid(vertex_range_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - provided *vertex_range_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!gpu_buffer_range_is_valid(index_range_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - provided *index_range_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(find_by_name(registry_, resource_name_, &tmp_index)) {   // リソースの重複チェック
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - provided resource name is already registered.", resource_registry_result_to_str(ret));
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
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - free slot not found.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // リソース名称生成
    ret_choco_string = choco_string_create_from_c_string(resource_name_, &tmp_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_registry_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - choco_string_create_from_c_string failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Commit.
    // entry登録, 所有権移動commit(gpu_buffer_rangeはスタック領域にメモリ確保されたローカル変数の場合があるため値コピー)
    registry_->entries[tmp_index].cpu_resource = *geometry_;
    registry_->entries[tmp_index].vbo_range = *vertex_range_;
    registry_->entries[tmp_index].ebo_range = *index_range_;
    registry_->entries[tmp_index].resource_name = tmp_name;
    registry_->entries[tmp_index].reference_count = 1;

    // Postconditions.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_registry_register(%s) - Postcondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *geometry_ = NULL;
    memset(vertex_range_, 0, sizeof(gpu_buffer_range_t));
    memset(index_range_, 0, sizeof(gpu_buffer_range_t));
    tmp_name = NULL;
    *out_geometry_id_ = (uint16_t)tmp_index;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    if(RESOURCE_REGISTRY_DATA_CORRUPTED != ret) {
        if(NULL != tmp_name) {
            choco_string_destroy(&tmp_name);
        }
    }
    return ret;
}

resource_registry_result_t ui_mesh_geometry_registry_release(ui_mesh_geometry_registry_t* registry_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, uint16_t geometry_id_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    // releaseはregistryの中身を変化させるため、念のため全体をvalidationする。
    // ただ、releaseは単一entryのみの変更であるため、パフォーマンスに問題が出る場合はvalidationの範囲を狭めてもよい
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_mesh_geometry_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_mesh_geometry_registry_release(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!geometry_id_is_in_range(registry_, geometry_id_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_mesh_geometry_registry_release(%s) - Provided geometry_id_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!registry_entry_is_registered(&registry_->entries[geometry_id_])) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("ui_mesh_geometry_registry_release(%s) - provided geometry_id_ entry is empty.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Commit.
    if(1 == registry_->entries[geometry_id_].reference_count) {
        if(RESOURCE_REGISTRY_SUCCESS != registry_entry_deinitialize(&registry_->entries[geometry_id_], vbo_manager_, ebo_manager_)) {
            ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
            ERROR_MESSAGE("ui_mesh_geometry_registry_release(%s) - registry_entry_deinitialize failed.", resource_registry_result_to_str(ret));
            goto cleanup;
        }
    } else {
        registry_->entries[geometry_id_].reference_count--;
    }

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

bool ui_mesh_geometry_registry_is_valid(const ui_mesh_geometry_registry_t* registry_) {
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
static resource_registry_result_t registry_entry_deinitialize(registry_entry_t* entry_, gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    if(NULL == entry_ || NULL == vbo_manager_ || NULL == ebo_manager_) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        goto cleanup;
    }

    ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &entry_->vbo_range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("registry_entry_deinitialize(%s) - gpu_buffer_manager_free failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    memset(&entry_->vbo_range, 0, sizeof(gpu_buffer_range_t));

    ret_buffer_manager = gpu_buffer_manager_free(ebo_manager_, &entry_->ebo_range.allocation_info);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("registry_entry_deinitialize(%s) - gpu_buffer_manager_free failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    memset(&entry_->ebo_range, 0, sizeof(gpu_buffer_range_t));

    ui_mesh_geometry_destroy(&entry_->cpu_resource);
    choco_string_destroy(&entry_->resource_name);
    entry_->reference_count = 0;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

// ============================================================
// State Queries
// ============================================================
/*
 * Geometry IDがRegistryのEntry配列の範囲内にあることを判定する。
 *
 * - registry_がNULLの場合はfalseを返す。
 * - geometry_id_がmax_geometry_count未満であることを確認する。
 * - 対象Entryの登録状態やcanonical validityは検査しない。
 * - Geometry ID = 0も有効なindexとして扱う。
 * - RegistryおよびEntryの状態を変更しない。
 */
static bool geometry_id_is_in_range(const ui_mesh_geometry_registry_t* registry_, uint16_t geometry_id_) {
    if(NULL == registry_) {
        return false;
    }
    if(registry_->max_geometry_count <= (size_t)geometry_id_) {
        return false;
    }
    return true;
}

/*
 * EntryがEmpty Stateの構造的条件を満たすことを判定する。
 *
 * Empty State:
 * - Resource NameとCPU GeometryのポインタがNULLである。
 * - VBO Buffer Rangeのallocation_infoと
 *   draw_rangeの各Fieldがゼロ状態である。
 * - Reference Countが0である。
 *
 * - NULL EntryはEmpty Stateとして扱わない。
 * - いずれかの条件が成立しない場合はfalseを返す。
 * - Resource Name、CPU Geometry、VBO Rangeの
 *   canonical validityは検査しない。
 * - 本Predicateは新規登録可能なEntryの判定にも使用する。
 *
 * - !registry_entry_is_registered()と同義ではない。
 *   Corrupted Entryは両Predicateでfalseとなる場合がある。
 */
static bool registry_entry_is_empty(const registry_entry_t* entry_) {
    if(NULL == entry_) {
        return false;
    }
    if(NULL != entry_->resource_name || NULL != entry_->cpu_resource) {
        return false;
    }

    if(0 != entry_->vbo_range.allocation_info.allocated_size) {
        return false;
    }
    if(0 != entry_->vbo_range.allocation_info.node_index) {
        return false;
    }
    if(0 != entry_->vbo_range.allocation_info.offset) {
        return false;
    }
    if(NULL != entry_->vbo_range.allocation_info.owner) {
        return false;
    }
    if(0 != entry_->vbo_range.draw_range.first) {
        return false;
    }
    if(0 != entry_->vbo_range.draw_range.count) {
        return false;
    }

    if(0 != entry_->ebo_range.allocation_info.allocated_size) {
        return false;
    }
    if(0 != entry_->ebo_range.allocation_info.node_index) {
        return false;
    }
    if(0 != entry_->ebo_range.allocation_info.offset) {
        return false;
    }
    if(NULL != entry_->ebo_range.allocation_info.owner) {
        return false;
    }
    if(0 != entry_->ebo_range.draw_range.first) {
        return false;
    }
    if(0 != entry_->ebo_range.draw_range.count) {
        return false;
    }

    if(0 != entry_->reference_count) {
        return false;
    }
    return true;
}

/*
 * EntryがRegistered Stateの構造的条件を満たすことを判定する。
 *
 * Registered State:
 * - Resource NameとCPU GeometryのポインタがNULLではない。
 * - VBO Allocation Sizeが0ではない。
 * - VBO AllocationのownerがNULLではない。
 * - Draw RangeのVertex Countが0ではない。
 * - Reference Countが1以上である。
 *
 * - NULL EntryはRegistered Stateとして扱わない。
 * - いずれかの条件が成立しない場合はfalseを返す。
 * - Resource Name、CPU Geometry、VBO Rangeの
 *   canonical validityは本Predicateの検証対象に含まない。
 * - Registered Stateの完全な整合性は
 *   registry_entry_is_valid()が検証する。
 *
 * - !registry_entry_is_empty()と同義ではない。
 *   Corrupted Entryは両Predicateでfalseとなる場合がある。
 */
static bool registry_entry_is_registered(const registry_entry_t* entry_) {
    if(NULL == entry_) {
        return false;
    }
    if(NULL == entry_->resource_name || NULL == entry_->cpu_resource) {
        return false;
    }

    if(0 == entry_->vbo_range.allocation_info.allocated_size) {
        return false;
    }
    if(NULL == entry_->vbo_range.allocation_info.owner) {
        return false;
    }
    if(0 == entry_->vbo_range.draw_range.count) {
        return false;
    }

    if(0 == entry_->ebo_range.allocation_info.allocated_size) {
        return false;
    }
    if(NULL == entry_->ebo_range.allocation_info.owner) {
        return false;
    }
    if(0 == entry_->ebo_range.draw_range.count) {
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
/*
 * Entryのcanonical validityを判定する。
 *
 * Validation Scope:
 * - NULL Entryはinvalidとする。
 * - Empty Stateの構造的条件を満たすEntryはvalidとする。
 * - Empty StateでないEntryはRegistered Stateの
 *   構造的条件を満たす必要がある。
 * - Registered Stateでは、Resource NameがGeneral Allocator管理下の
 *   current live allocationであることを確認する。
 * - Resource NameがvalidなChoco Stringであり、
 *   空文字列ではないことを確認する。
 * - CPU GeometryがGeneral Allocator管理下の
 *   current live allocationであることを確認する。
 * - CPU GeometryとVBO Rangeのcanonical validityを検証する。
 *
 * - Empty / Registeredのどちらにも該当しないEntryはinvalidとする。
 * - Reference CountとResourceの登録状態の矛盾を検出する。
 * - Resource Nameの内部bufferの整合性は
 *   Choco Stringのcanonical validatorに委譲する。
 * - CPU Geometryの内部整合性は
 *   UI Mesh Geometryのcanonical validatorに委譲する。
 * - VBO Allocation Descriptorの内部整合性は
 *   gpu_buffer_range_is_valid()に委譲する。
 *
 * - 本ValidatorはEntryの状態を変更しない。
 */
// TODO: registry, vbo_range, ebo_rangeの相互関係のvalidationを追加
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
    if(NULL == entry_->resource_name || NULL == entry_->cpu_resource) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(entry_->resource_name)) {
        return false;
    }
    if(!choco_string_is_valid(entry_->resource_name)) {
        return false;
    }
    if(0 == choco_string_length(entry_->resource_name)) {
        return false;
    }

    if(!general_allocator_ptr_is_allocated(entry_->cpu_resource)) {
        return false;
    }
    if(!ui_mesh_geometry_is_valid(entry_->cpu_resource)) {
        return false;
    }

    if(!gpu_buffer_range_is_valid(&entry_->vbo_range)) {
        return false;
    }
    if(!gpu_buffer_range_is_valid(&entry_->ebo_range)) {
        return false;
    }

    return true;
}

// ============================================================
// Lookup
// ============================================================
/*
 * Resource Nameに対応するRegistered Entryを検索する。
 *
 * - Entry配列を先頭から走査し、
 *   Registered Stateの構造的条件を満たすEntryのみ検索する。
 * - Resource Nameの比較はChoco Stringへ委譲する。
 * - 発見した場合、対応するEntry indexをout_index_へ出力する。
 * - 未発見の場合はfalseを返し、out_index_を変更しない。
 * - NULL引数の場合もfalseを返す。
 *
 * Validation:
 * - 本HelperはRegistry全体やEntryのcanonical validationを行わない。
 * - 検索対象のRegistryと登録済みResourceについては、
 *   callerが成立済みのinternal contractを保証する。
 * - Entryのcorruptionを診断することは本Helperの責務ではない。
 * - Registered Stateを満たさないEntryは検索対象から除外する。
 *
 * - RegistryおよびReference Countを変更しない。
 */
static bool find_by_name(const ui_mesh_geometry_registry_t* registry_, const char* name_, size_t* out_index_) {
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
