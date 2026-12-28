// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/registries/texture/texture_registry.h"

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "config/build_config.h"

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"
#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/containers/choco_string.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_texture_types.h"

#include "engine/systems/renderer/resources/textures/texture_resource.h"
#include "engine/systems/renderer/resources/textures/builtin/builtin_texture.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_err_utils.h"

// ============================================================
// Private Type Definitions
// ============================================================
/**
 * @brief Texture Resourceの登録情報。
 *
 * @note Empty Stateでは両PointerがNULLかつreference_countが0となる。
 * @note Registered Stateでは両Pointerが非NULLかつreference_countが1以上となる。
 */
typedef struct registry_entry {
    choco_string_t* resource_name;          /**< Owned */
    texture_resource_t* texture_resource;   /**< Owned */
    uint16_t reference_count;               /**< 利用権の数 */
} registry_entry_t;

/**
 * @brief Texture Registryの内部状態。
 *
 * @note 利用可能な状態ではmax_texture_countは1以上UINT16_MAX以下であり、
 *       entriesは非NULLとなる。
 * @note max_texture_countが0の場合、Registryのlogical lifetimeは終了している。
 */
struct texture_registry {
    size_t max_texture_count;   /**< Entry配列の容量 */
    registry_entry_t* entries;  /**< Subsystem Allocatorが管理するEntry配列 */
};

// ============================================================
// Private Constants
// ============================================================
static const char* const s_builtin_texture_names[MAX_BUILTIN_TEXTURE_COUNT] = {
    [BUILTIN_TEXTURE_ID_RED]         = "builtin.red",
    [BUILTIN_TEXTURE_ID_GREEN]       = "builtin.green",
    [BUILTIN_TEXTURE_ID_BLUE]        = "builtin.blue",
    [BUILTIN_TEXTURE_ID_WHITE]       = "builtin.white",
    [BUILTIN_TEXTURE_ID_FLAT_NORMAL] = "builtin.flat_normal",
};

// ============================================================
// Private Function Declarations
// ============================================================
// Lifecycle
static void registry_entry_deinitialize(registry_entry_t* entry_);
static resource_registry_result_t builtin_textures_initialize(texture_registry_t* registry_, renderer_backend_context_t* backend_context_);

// State Queries
static bool texture_id_is_in_range(const texture_registry_t* registry_, uint16_t texture_id_);
static bool registry_entry_is_empty(const registry_entry_t* entry_);
static bool registry_entry_is_registered(const registry_entry_t* entry_);
static bool texture_id_is_builtin(uint16_t texture_id_);

// Validation
static bool registry_entry_is_valid(const registry_entry_t* entry_);

// Lookup
static bool find_by_name(const texture_registry_t* registry_, const char* name_, size_t* out_index_);

// ============================================================
// Public API
// ============================================================
/*
 * API-specific Validation Policy
 *
 * Preconditions:
 * - allocator_とout_registry_のNULL、および*out_registry_の
 *   NULL初期化状態を全Build Modeで検査する。
 * - 最大登録数が1以上UINT16_MAX以下であることを確認する。
 * - size_mul_checked()によってEntry配列のサイズ計算に
 *   overflowが発生しないことを確認する。
 * - Subsystem Allocatorの内部整合性とallocationの成立条件は、
 *   下位Allocator APIのcontractとvalidationに委ねる。
 *
 * Construction:
 * - Allocation開始前にrollback pointを取得する。
 * - Registry本体とEntry配列をSubsystem Allocatorから確保する。
 * - zero-initialized storageによって全EntryがEmpty Stateとなる。
 *
 * Result Validation:
 * - DEBUG / TESTでは、生成したRegistry全体を
 *   canonical validationしてからcallerへ公開する。
 * - RELEASEでは、構築処理とSubsystem Allocatorの
 *   zero-initialization contractを信頼する。
 *
 * Failure:
 * - 回復可能な構築失敗ではAllocatorをrollbackし、
 *   構築前のallocation stateを復元する。
 * - rollback自体が失敗した場合はDATA_CORRUPTEDとする。
 * - DATA_CORRUPTEDの場合は通常のrollbackを行わない。
 * - 回復可能な失敗ではout_registry_を変更しない。
 *
 * Postconditions:
 * - Result validation済みのRegistryを出力するだけであり、
 *   出力後に追加のcanonical validationは実行しない。
 */

// max_texture_count_にはbuiltin textureの数は含まない
resource_registry_result_t texture_registry_create(size_t max_texture_count_, subsystem_allocator_t* allocator_, renderer_backend_context_t* backend_context_, texture_registry_t** out_registry_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;

    texture_registry_t* tmp_registry = NULL;
    registry_entry_t* tmp_entries = NULL;

    size_t total_texture_count = 0;
    size_t array_size = 0;
    subsystem_allocator_rollback_point_t rollback_point = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_registry_, ret, RESOURCE_REGISTRY_BAD_OPERATION);
    if(0 == max_texture_count_ || (UINT16_MAX - MAX_BUILTIN_TEXTURE_COUNT) < max_texture_count_) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("texture_registry_create(%s) - Provided max_texture_count_ is not valid.", resource_registry_result_to_str(RESOURCE_REGISTRY_INVALID_ARGUMENT));
        goto cleanup;
    }
    total_texture_count = max_texture_count_ + MAX_BUILTIN_TEXTURE_COUNT;
    if(!size_mul_checked(total_texture_count, sizeof(registry_entry_t), &array_size)) {
        ret = RESOURCE_REGISTRY_OVERFLOW;
        ERROR_MESSAGE("texture_registry_create(%s) - array size overflow.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    ret_subsystem_allocator = subsystem_allocator_rollback_point_get(allocator_, &rollback_point);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("texture_registry_create(%s) - subsystem_allocator_rollback_point_get failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(texture_registry_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_registry);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("texture_registry_create(%s) - Failed to allocate registry instance. target=texture_registry_create, bytes=%zu, max_texture_count=%zu", resource_registry_result_to_str(ret), sizeof(texture_registry_t), max_texture_count_);
        goto cleanup;
    }

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, array_size, SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_entries);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_registry_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("texture_registry_create(%s) - allocation failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    tmp_registry->max_texture_count = total_texture_count;
    tmp_registry->entries = tmp_entries;

    ret = builtin_textures_initialize(tmp_registry, backend_context_);
    if(RESOURCE_REGISTRY_SUCCESS != ret) {
        ERROR_MESSAGE("texture_registry_create(%s) - builtin_textures_initialize failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Result validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_registry_is_valid(tmp_registry)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_registry_create(%s) - Result validation failed.", resource_registry_result_to_str(ret));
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
            ERROR_MESSAGE("texture_registry_create(%s) - subsystem_allocator rollback failed.", resource_registry_result_to_str(ret));
            goto cleanup;
        }
    }
    return ret;
}

void texture_registry_deinitialize(texture_registry_t* registry_) {
    if(NULL == registry_) {
        ERROR_MESSAGE("texture_registry_deinitialize(%s) - provided registry_ is NULL.", resource_registry_result_to_str(RESOURCE_REGISTRY_INVALID_ARGUMENT));
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_registry_is_valid(registry_)) {
        ERROR_MESSAGE("texture_registry_deinitialize(%s) - texture_registry_t internal state is corrupted.", resource_registry_result_to_str(RESOURCE_REGISTRY_DATA_CORRUPTED));
        return;
    }
#endif
    for(size_t i = 0; i != registry_->max_texture_count; ++i) {
        registry_entry_deinitialize(&registry_->entries[i]);
    }
    registry_->max_texture_count = 0;
}

resource_registry_result_t texture_registry_exists(const texture_registry_t* registry_, const char* resource_name_, bool* out_exists_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    size_t tmp_id = 0;
    bool exists = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if('\0' == resource_name_[0]) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("texture_registry_exists(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_registry_exists(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    exists = find_by_name(registry_, resource_name_, &tmp_id);
    *out_exists_ = exists;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t texture_registry_exists_by_id(const texture_registry_t* registry_, uint16_t texture_id_, bool* out_exists_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool exists = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_registry_exists_by_id(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    if(!texture_id_is_in_range(registry_, texture_id_)) {
        exists = false;
    } else if(registry_entry_is_registered(&registry_->entries[texture_id_])) {
        exists = true;
    } else {
        exists = false;
    }

    *out_exists_ = exists;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

const texture_resource_t* texture_registry_resource_get(const texture_registry_t* registry_, uint16_t texture_id_) {
    if(NULL == registry_) {
        ERROR_MESSAGE("texture_registry_resource_get(%s) - provided registry_ is not valid.", resource_registry_result_to_str(RESOURCE_REGISTRY_INVALID_ARGUMENT));
        return NULL;
    }
    if(!texture_id_is_in_range(registry_, texture_id_)) {
        ERROR_MESSAGE("texture_registry_resource_get(%s) - provided texture_id_ is not valid.", resource_registry_result_to_str(RESOURCE_REGISTRY_INVALID_ARGUMENT));
        return NULL;
    }
    if(!registry_entry_is_registered(&registry_->entries[texture_id_])) {
        ERROR_MESSAGE("texture_registry_resource_get(%s) - provided texture_id_ is not registered.", resource_registry_result_to_str(RESOURCE_REGISTRY_BAD_OPERATION));
        return NULL;
    }

    return registry_->entries[texture_id_].texture_resource;
}

resource_registry_result_t texture_registry_resource_name_get(const texture_registry_t* registry_, uint16_t texture_id_, const char** out_resource_name_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_resource_name_, ret, RESOURCE_REGISTRY_BAD_OPERATION);
    if(!texture_id_is_in_range(registry_, texture_id_)) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("texture_registry_resource_name_get(%s) - provided texture_id_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!registry_entry_is_registered(&registry_->entries[texture_id_])) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("texture_registry_resource_name_get(%s) - Provided texture_id_ is not registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    *out_resource_name_ = choco_string_c_str(registry_->entries[texture_id_].resource_name);

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t texture_registry_acquire(texture_registry_t* registry_, const char* resource_name_, uint16_t* out_texture_id_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    size_t tmp_index = 0;
    uint16_t tmp_texture_id = 0;
    uint16_t tmp_reference_count = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_id_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if('\0' == resource_name_[0]) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("texture_registry_acquire(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_registry_acquire(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!find_by_name(registry_, resource_name_, &tmp_index)) {   // リソースの登録状態確認
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("texture_registry_acquire(%s) - Provided resource name is not registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_to_u16_checked(tmp_index, &tmp_texture_id)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_registry_acquire(%s) - Resource registry is corrupted.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(texture_id_is_builtin(tmp_texture_id)) {
        *out_texture_id_ = tmp_texture_id;
        ret = RESOURCE_REGISTRY_SUCCESS;
        goto cleanup;
    }
    if(!u16_add_checked(registry_->entries[tmp_index].reference_count, 1, &tmp_reference_count)) {
        ret = RESOURCE_REGISTRY_LIMIT_EXCEEDED;
        ERROR_MESSAGE("texture_registry_acquire(%s) - Reference count overflow.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    registry_->entries[tmp_index].reference_count = tmp_reference_count;
    *out_texture_id_ = tmp_texture_id;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

resource_registry_result_t texture_registry_register(texture_registry_t* registry_, const char* resource_name_, texture_resource_t** texture_resource_, uint16_t* out_texture_id_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    size_t tmp_index = 0;
    bool found_free_slot = false;
    choco_string_t* tmp_name = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(texture_resource_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(*texture_resource_, ret, RESOURCE_REGISTRY_BAD_OPERATION);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_id_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    if('\0' == resource_name_[0]) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("texture_registry_register(%s) - provided resource name is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_registry_register(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!texture_resource_is_valid(*texture_resource_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("texture_registry_register(%s) - Provided *texture_resource_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(find_by_name(registry_, resource_name_, &tmp_index)) {   // リソースの重複チェック
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("texture_registry_register(%s) - provided resource name is already registered.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Preflight.
    for(size_t i = MAX_BUILTIN_TEXTURE_COUNT; i != registry_->max_texture_count; ++i) {
        if(registry_entry_is_empty(&registry_->entries[i])) {
            found_free_slot = true;
            tmp_index = i;
            break;
        }
    }
    if(!found_free_slot) {
        ret = RESOURCE_REGISTRY_LIMIT_EXCEEDED;
        ERROR_MESSAGE("texture_registry_register(%s) - free slot not found.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // リソース名称生成
    ret_choco_string = choco_string_create_from_c_string(resource_name_, &tmp_name);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_registry_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("texture_registry_register(%s) - choco_string_create_from_c_string failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Commit.
    // entry登録, 所有権移動commit
    registry_->entries[tmp_index].texture_resource = *texture_resource_;
    registry_->entries[tmp_index].resource_name = tmp_name;
    registry_->entries[tmp_index].reference_count = 1;

    // Postconditions.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_registry_register(%s) - Postcondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Output.
    *texture_resource_ = NULL;
    tmp_name = NULL;

    *out_texture_id_ = (uint16_t)tmp_index;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    if(RESOURCE_REGISTRY_DATA_CORRUPTED != ret) {
        if(NULL != tmp_name) {
            choco_string_destroy(&tmp_name);
        }
    }
    return ret;
}

resource_registry_result_t texture_registry_release(texture_registry_t* registry_, uint16_t texture_id_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_registry_is_valid(registry_)) {
        ret = RESOURCE_REGISTRY_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_registry_release(%s) - Precondition validation failed for 'registry_'.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!texture_id_is_in_range(registry_, texture_id_)) {
        ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("texture_registry_release(%s) - Provided texture_id_ is not valid.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(!registry_entry_is_registered(&registry_->entries[texture_id_])) {
        ret = RESOURCE_REGISTRY_BAD_OPERATION;
        ERROR_MESSAGE("texture_registry_release(%s) - provided texture id entry is empty.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    if(texture_id_is_builtin(texture_id_)) {
        ret = RESOURCE_REGISTRY_SUCCESS;
        goto cleanup;
    }

    // Commit.
    if(1 == registry_->entries[texture_id_].reference_count) {
        registry_entry_deinitialize(&registry_->entries[texture_id_]);
    } else {
        registry_->entries[texture_id_].reference_count--;
    }

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    return ret;
}

// AI(Chat GPT) Generated.
bool texture_registry_is_valid(const texture_registry_t* registry_) {
    if(NULL == registry_) {
        return false;
    }
    if(MAX_BUILTIN_TEXTURE_COUNT >= registry_->max_texture_count || UINT16_MAX < registry_->max_texture_count) {
        return false;
    }
    if(NULL == registry_->entries) {
        return false;
    }
    for(size_t i = 0; i != MAX_BUILTIN_TEXTURE_COUNT; ++i) {
        if(!registry_entry_is_registered(&registry_->entries[i])) {
            return false;
        }
        if(1 != registry_->entries[i].reference_count) {
            return false;
        }
    }

#if ENABLE_VALID_DEEP == 1
    // Builtin Texture Entries.
    for(size_t i = 0; i != MAX_BUILTIN_TEXTURE_COUNT; ++i) {
        const registry_entry_t* entry = &registry_->entries[i];

        if(!registry_entry_is_valid(entry)) {
            return false;
        }
        if(!choco_string_is_equal(choco_string_c_str(entry->resource_name), s_builtin_texture_names[i])) {
            return false;
        }
    }

    // Regular Texture Entries.
    for(size_t i = MAX_BUILTIN_TEXTURE_COUNT;
        i != registry_->max_texture_count; ++i) {
        const registry_entry_t* entry = &registry_->entries[i];

        if(!registry_entry_is_valid(entry)) {
            return false;
        }
        if(registry_entry_is_empty(entry)) {
            continue;
        }

        for(size_t j = 0; j != MAX_BUILTIN_TEXTURE_COUNT; ++j) {
            if(choco_string_is_equal(choco_string_c_str(entry->resource_name), s_builtin_texture_names[j])) {
                return false;
            }
        }
    }
#endif

    return true;
}

// ============================================================
// Lifecycle
// ============================================================
/**
 * @brief Entryが所有するResourceを破棄し、Reference Countを0にする。
 *
 * @param[in,out] entry_ 終了処理対象のEntry
 *
 * @pre 非NULLのentry_は有効なEntryであること。
 * @post 正常終了時、EntryはEmpty Stateとなる。
 */
static void registry_entry_deinitialize(registry_entry_t* entry_) {
    if(NULL == entry_) {
        return;
    }
    choco_string_destroy(&entry_->resource_name);
    texture_resource_destroy(&entry_->texture_resource);
    entry_->reference_count = 0;
}

static resource_registry_result_t builtin_textures_initialize(texture_registry_t* registry_, renderer_backend_context_t* backend_context_) {
    resource_registry_result_t ret = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;
    choco_string_result_t ret_choco_string = CHOCO_STRING_INVALID_ARGUMENT;

    texture_resource_t* tmp_texture_builtin_red = NULL;
    texture_resource_t* tmp_texture_builtin_green = NULL;
    texture_resource_t* tmp_texture_builtin_blue = NULL;
    texture_resource_t* tmp_texture_builtin_white = NULL;
    texture_resource_t* tmp_texture_builtin_flat_normal = NULL;

    choco_string_t* builtin_texture_name_red = NULL;
    choco_string_t* builtin_texture_name_green = NULL;
    choco_string_t* builtin_texture_name_blue = NULL;
    choco_string_t* builtin_texture_name_white = NULL;
    choco_string_t* builtin_texture_name_flat_normal = NULL;

    texture_gpu_config_t gpu_config;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RESOURCE_REGISTRY_INVALID_ARGUMENT);

    gpu_config.format = TEXTURE_FORMAT_RGB8;
    gpu_config.mag_filter_config = TEXTURE_MAG_FILTER_CONFIG_NEAREST;
    gpu_config.min_filter_config = TEXTURE_MIN_FILTER_CONFIG_NEAREST;
    gpu_config.wrap_config_s_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
    gpu_config.wrap_config_t_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;

    // Resource Create
    // Builtin Texture Red
    ret_texture = texture_resource_create(backend_context_, &gpu_config, 1, 1, builtin_texture_red_pixels_get(), &tmp_texture_builtin_red);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = resource_registry_result_convert_texture(ret_texture);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - texture_resource_create failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_create_from_c_string(s_builtin_texture_names[BUILTIN_TEXTURE_ID_RED], &builtin_texture_name_red);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_registry_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - choco_string_create_from_c_string failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Builtin Texture Green
    ret_texture = texture_resource_create(backend_context_, &gpu_config, 1, 1, builtin_texture_green_pixels_get(), &tmp_texture_builtin_green);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = resource_registry_result_convert_texture(ret_texture);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - texture_resource_create failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_create_from_c_string(s_builtin_texture_names[BUILTIN_TEXTURE_ID_GREEN], &builtin_texture_name_green);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_registry_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - choco_string_create_from_c_string failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Builtin Texture Blue
    ret_texture = texture_resource_create(backend_context_, &gpu_config, 1, 1, builtin_texture_blue_pixels_get(), &tmp_texture_builtin_blue);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = resource_registry_result_convert_texture(ret_texture);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - texture_resource_create failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_create_from_c_string(s_builtin_texture_names[BUILTIN_TEXTURE_ID_BLUE], &builtin_texture_name_blue);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_registry_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - choco_string_create_from_c_string failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Builtin Texture White
    ret_texture = texture_resource_create(backend_context_, &gpu_config, 1, 1, builtin_texture_white_pixels_get(), &tmp_texture_builtin_white);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = resource_registry_result_convert_texture(ret_texture);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - texture_resource_create failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_create_from_c_string(s_builtin_texture_names[BUILTIN_TEXTURE_ID_WHITE], &builtin_texture_name_white);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_registry_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - choco_string_create_from_c_string failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Builtin Texture Flat Normal
    ret_texture = texture_resource_create(backend_context_, &gpu_config, 1, 1, builtin_texture_flat_normal_pixels_get(), &tmp_texture_builtin_flat_normal);
    if(TEXTURE_SUCCESS != ret_texture) {
        ret = resource_registry_result_convert_texture(ret_texture);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - texture_resource_create failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }
    ret_choco_string = choco_string_create_from_c_string(s_builtin_texture_names[BUILTIN_TEXTURE_ID_FLAT_NORMAL], &builtin_texture_name_flat_normal);
    if(CHOCO_STRING_SUCCESS != ret_choco_string) {
        ret = resource_registry_result_convert_choco_string(ret_choco_string);
        ERROR_MESSAGE("builtin_textures_initialize(%s) - choco_string_create_from_c_string failed.", resource_registry_result_to_str(ret));
        goto cleanup;
    }

    // Commit.
    // entry登録, 所有権移動commit
    registry_->entries[BUILTIN_TEXTURE_ID_RED].texture_resource = tmp_texture_builtin_red;
    registry_->entries[BUILTIN_TEXTURE_ID_RED].resource_name = builtin_texture_name_red;
    registry_->entries[BUILTIN_TEXTURE_ID_RED].reference_count = 1;

    registry_->entries[BUILTIN_TEXTURE_ID_GREEN].texture_resource = tmp_texture_builtin_green;
    registry_->entries[BUILTIN_TEXTURE_ID_GREEN].resource_name = builtin_texture_name_green;
    registry_->entries[BUILTIN_TEXTURE_ID_GREEN].reference_count = 1;

    registry_->entries[BUILTIN_TEXTURE_ID_BLUE].texture_resource = tmp_texture_builtin_blue;
    registry_->entries[BUILTIN_TEXTURE_ID_BLUE].resource_name = builtin_texture_name_blue;
    registry_->entries[BUILTIN_TEXTURE_ID_BLUE].reference_count = 1;

    registry_->entries[BUILTIN_TEXTURE_ID_WHITE].texture_resource = tmp_texture_builtin_white;
    registry_->entries[BUILTIN_TEXTURE_ID_WHITE].resource_name = builtin_texture_name_white;
    registry_->entries[BUILTIN_TEXTURE_ID_WHITE].reference_count = 1;

    registry_->entries[BUILTIN_TEXTURE_ID_FLAT_NORMAL].texture_resource = tmp_texture_builtin_flat_normal;
    registry_->entries[BUILTIN_TEXTURE_ID_FLAT_NORMAL].resource_name = builtin_texture_name_flat_normal;
    registry_->entries[BUILTIN_TEXTURE_ID_FLAT_NORMAL].reference_count = 1;

    tmp_texture_builtin_red = NULL;
    tmp_texture_builtin_green = NULL;
    tmp_texture_builtin_blue = NULL;
    tmp_texture_builtin_white = NULL;
    tmp_texture_builtin_flat_normal = NULL;

    builtin_texture_name_red = NULL;
    builtin_texture_name_green = NULL;
    builtin_texture_name_blue = NULL;
    builtin_texture_name_white = NULL;
    builtin_texture_name_flat_normal = NULL;

    ret = RESOURCE_REGISTRY_SUCCESS;

cleanup:
    if(RESOURCE_REGISTRY_DATA_CORRUPTED == ret || RESOURCE_REGISTRY_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_texture_builtin_red) {
        texture_resource_destroy(&tmp_texture_builtin_red);
    }
    if(NULL != tmp_texture_builtin_green) {
        texture_resource_destroy(&tmp_texture_builtin_green);
    }
    if(NULL != tmp_texture_builtin_blue) {
        texture_resource_destroy(&tmp_texture_builtin_blue);
    }
    if(NULL != tmp_texture_builtin_white) {
        texture_resource_destroy(&tmp_texture_builtin_white);
    }
    if(NULL != tmp_texture_builtin_flat_normal) {
        texture_resource_destroy(&tmp_texture_builtin_flat_normal);
    }

    if(NULL != builtin_texture_name_red) {
        choco_string_destroy(&builtin_texture_name_red);
    }
    if(NULL != builtin_texture_name_green) {
        choco_string_destroy(&builtin_texture_name_green);
    }
    if(NULL != builtin_texture_name_blue) {
        choco_string_destroy(&builtin_texture_name_blue);
    }
    if(NULL != builtin_texture_name_white) {
        choco_string_destroy(&builtin_texture_name_white);
    }
    if(NULL != builtin_texture_name_flat_normal) {
        choco_string_destroy(&builtin_texture_name_flat_normal);
    }

    return ret;
}

// ============================================================
// State Queries
// ============================================================
/**
 * @brief Texture IDがEntry配列の範囲内にあるか判定する。
 *
 * @param[in] registry_ 対象のRegistry
 * @param[in] texture_id_ 判定対象のTexture ID
 *
 * @retval true 範囲内
 * @retval false 範囲外、またはregistry_がNULL
 */
static bool texture_id_is_in_range(const texture_registry_t* registry_, uint16_t texture_id_) {
    if(NULL == registry_) {
        return false;
    }
    if(registry_->max_texture_count <= (size_t)texture_id_) {
        return false;
    }
    return true;
}

/**
 * @brief EntryがEmpty Stateの構造的条件を満たすか判定する。
 *
 * @param[in] entry_ 判定対象のEntry
 *
 * @retval true Empty State
 * @retval false Empty Stateではない、またはentry_がNULL
 */
static bool registry_entry_is_empty(const registry_entry_t* entry_) {
    if(NULL == entry_) {
        return false;
    }
    if(NULL != entry_->resource_name) {
        return false;
    }
    if(NULL != entry_->texture_resource) {
        return false;
    }
    if(0 != entry_->reference_count) {
        return false;
    }
    return true;
}

/**
 * @brief EntryがRegistered Stateの構造的条件を満たすか判定する。
 *
 * @param[in] entry_ 判定対象のEntry
 *
 * @retval true Registered State
 * @retval false Registered Stateではない、またはentry_がNULL
 */
static bool registry_entry_is_registered(const registry_entry_t* entry_) {
    if(NULL == entry_) {
        return false;
    }
    if(NULL == entry_->resource_name) {
        return false;
    }
    if(NULL == entry_->texture_resource) {
        return false;
    }
    if(0 == entry_->reference_count) {
        return false;
    }
    return true;
}

static bool texture_id_is_builtin(uint16_t texture_id_) {
    return texture_id_ < MAX_BUILTIN_TEXTURE_COUNT;
}

// ============================================================
// Validation
// ============================================================
/**
 * @brief EntryのCanonical Validityを検証する。
 *
 * @param[in] entry_ 検証対象のEntry
 *
 * @retval true Empty State、または所有ResourceとResource Nameが有効なRegistered State
 * @retval false Entryが無効
 */
static bool registry_entry_is_valid(const registry_entry_t* entry_) {
    if(NULL == entry_) {
        return false;
    }

    if(registry_entry_is_empty(entry_)) {
        return true;
    }
    if(!registry_entry_is_registered(entry_)) {
        return false;
    }

    if(!general_allocator_ptr_is_allocated(entry_->resource_name)) {
        return false;
    }

    // 登録済みentryの検査
    if(!choco_string_is_valid(entry_->resource_name)) {
        return false;
    }
    if(0 == choco_string_length(entry_->resource_name)) {
        return false;
    }
    if(!texture_resource_is_valid(entry_->texture_resource)) {
        return false;
    }
    return true;
}

// ============================================================
// Lookup
// ============================================================
/**
 * @brief 指定名に対応するRegistered Entryを検索する。
 *
 * @param[in] registry_ 検索対象のRegistry
 * @param[in] name_ 検索するResource Name
 * @param[out] out_index_ Entry Indexの格納先
 *
 * @pre registry_は有効なRegistryであること。
 * @pre name_はNUL終端文字列であること。
 *
 * @post 発見時、Entry Indexを*out_index_に格納する。
 * @post 未発見時、出力先は変更されない。
 *
 * @retval true 発見
 * @retval false 未発見、またはNULL引数
 */
static bool find_by_name(const texture_registry_t* registry_, const char* name_, size_t* out_index_) {
    size_t tmp_slot = 0;
    bool found = false;

    if(NULL == name_ || NULL == registry_ || NULL == out_index_) {
        return false;
    }

    for(size_t i = 0; i != registry_->max_texture_count; ++i) {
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
