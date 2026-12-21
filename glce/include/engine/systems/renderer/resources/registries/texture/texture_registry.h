// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @ingroup renderer
 * @file texture_registry.h
 * @author chocolate-pie24
 * @brief Texture Resourceの登録、検索および利用権管理を提供する。
 *
 * @par Module Boundary Contract
 * - Registryは登録済みTexture ResourceとResource Nameを所有する。
 * - Resource NameはRegistry内で一意とする。
 * - Texture IDはRegistry内でのみ有効であり、Resource解放後に再利用される場合がある。
 * - 利用権を取得したcallerはrelease()によって返却する責務を持つ。
 * - Borrowed Resourceは利用権の有効期間内でのみ使用できる。
 * - Registry本体とEntry配列のstorageはSubsystem Allocatorが管理する。
 * - callerはRegistryの利用期間中、Subsystem AllocatorのLifetimeを保証する。
 * - callerは登録済みResourceの破棄完了までBackend ContextのLifetimeを保証する。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_TEXTURE_TEXTURE_REGISTRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_TEXTURE_TEXTURE_REGISTRY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

/**
 * @brief Texture ResourceをReference Countによって管理するRegistry。
 */
typedef struct texture_registry texture_registry_t;

typedef struct subsystem_allocator subsystem_allocator_t;
typedef struct texture_resource texture_resource_t;

/**
 * @brief 指定容量のTexture Registryを生成する。
 *
 * @param[in] max_texture_count_ 最大登録数
 * @param[in,out] allocator_ Registryのstorageを提供するSubsystem Allocator
 * @param[out] out_registry_ 生成したRegistryの格納先
 *
 * @pre max_texture_count_は1以上UINT16_MAX以下であること。
 * @pre allocator_は有効なSubsystem Allocatorであること。
 * @pre out_registry_は非NULLであり、*out_registry_はNULLであること。
 *
 * @post 成功時、すべてのEntryは未登録状態となる。
 * @post 回復可能な失敗時、Allocatorのallocation stateと出力先は変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 生成成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_REGISTRY_BAD_OPERATION 操作条件不成立
 * @retval RESOURCE_REGISTRY_OVERFLOW 算術Overflow
 * @retval RESOURCE_REGISTRY_LIMIT_EXCEEDED 確保制限超過
 * @retval RESOURCE_REGISTRY_NO_MEMORY メモリ確保失敗
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED データの整合性異常
 * @retval RESOURCE_REGISTRY_UNDEFINED_ERROR 未分類のエラー
 */
resource_registry_result_t texture_registry_create(size_t max_texture_count_, subsystem_allocator_t* allocator_, texture_registry_t** out_registry_);

/**
 * @brief Reference Countに関係なく、登録済みResourceをすべて破棄する。
 *
 * @param[in,out] registry_ 終了処理対象のRegistry
 *
 * @pre registry_は有効なRegistryであること。
 * @pre callerはすべてのBorrowed Resourceの利用を終了していること。
 *
 * @post 正常終了時、Registry、Texture ID、利用権およびborrowは無効となる。
 * @post Registry本体とEntry配列のstorageは解放されない。
 */
void texture_registry_deinitialize(texture_registry_t* registry_);

/**
 * @brief 指定名のTexture Resourceが登録済みであるか確認する。
 *
 * @param[in] registry_ 検索対象のRegistry
 * @param[in] resource_name_ 検索するResource Name
 * @param[out] out_exists_ 登録状態の格納先
 *
 * @pre registry_は有効なRegistryであること。
 * @pre resource_name_は空でないNUL終端文字列であること。
 * @pre out_exists_は書き込み可能であること。
 *
 * @post 成功時、登録済みであればtrue、未登録であればfalseを出力する。
 * @post Reference Countは変更されない。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 検索成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED データの整合性異常
 */
resource_registry_result_t texture_registry_exists(const texture_registry_t* registry_, const char* resource_name_, bool* out_exists_);

resource_registry_result_t texture_registry_exists_by_id(const texture_registry_t* registry_, uint16_t texture_id_, bool* out_exists_);

/**
 * @brief 指定IDに対応するTexture Resourceをconst borrowとして取得する。
 *
 * @param[in] registry_ 取得元のRegistry
 * @param[in] texture_id_ 対象のTexture ID
 *
 * @pre registry_は有効なRegistryであること。
 * @pre texture_id_は登録済みの有効なIDであること。
 * @pre callerは対象Resourceの利用権を保持していること。
 *
 * @post 所有権およびReference Countは変更されない。
 *
 * @return 成功時はTexture Resourceへのconstポインタ、失敗時はNULL。
 */
const texture_resource_t* texture_registry_resource_get(const texture_registry_t* registry_, uint16_t texture_id_);

/**
 * @brief 登録済みTexture Resourceの利用権を取得する。
 *
 * @param[in,out] registry_ 対象のRegistry
 * @param[in] resource_name_ 対象のResource Name
 * @param[out] out_texture_id_ Texture IDの格納先
 *
 * @pre registry_は有効なRegistryであること。
 * @pre resource_name_は空でないNUL終端文字列であること。
 * @pre out_texture_id_は書き込み可能であること。
 *
 * @post 成功時、Reference Countを1増加させ、対応するTexture IDを出力する。
 * @post Resourceの所有権は変更されない。
 * @post 回復可能な失敗時、Reference Countと出力先は変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 利用権取得成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_REGISTRY_BAD_OPERATION Resource未登録
 * @retval RESOURCE_REGISTRY_LIMIT_EXCEEDED Reference Count上限超過
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED データの整合性異常
 */
resource_registry_result_t texture_registry_acquire(texture_registry_t* registry_, const char* resource_name_, uint16_t* out_texture_id_);

/**
 * @brief Texture Resourceを指定名で新規登録する。
 *
 * @param[in,out] registry_ 登録先のRegistry
 * @param[in] resource_name_ 登録するResource Name
 * @param[in,out] texture_resource_ 登録するResourceの所有ポインタ
 * @param[out] out_texture_id_ Texture IDの格納先
 *
 * @pre registry_は有効なRegistryであること。
 * @pre resource_name_は空でないNUL終端文字列であること。
 * @pre texture_resource_は非NULLであり、*texture_resource_はcallerが所有する有効なResourceであること。
 * @pre out_texture_id_は書き込み可能であること。
 *
 * @post 成功時、Resource Nameを複製してRegistryが所有する。
 * @post 成功時、Resourceの所有権をRegistryへ移譲し、*texture_resource_をNULLにする。
 * @post 成功時、Reference Countを1に設定し、Texture IDを出力する。
 * @post 回復可能な失敗時、登録状態、所有権および出力先は変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 登録成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_REGISTRY_BAD_OPERATION ResourceがNULL、または同名Resourceが登録済み
 * @retval RESOURCE_REGISTRY_LIMIT_EXCEEDED 登録数または下位処理の制限超過
 * @retval RESOURCE_REGISTRY_NO_MEMORY メモリ確保失敗
 * @retval RESOURCE_REGISTRY_OVERFLOW 算術Overflow
 * @retval RESOURCE_REGISTRY_RUNTIME_ERROR 実行時エラー
 * @retval RESOURCE_REGISTRY_UNDEFINED_ERROR 未分類のエラー
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED データの整合性異常
 */
resource_registry_result_t texture_registry_register(texture_registry_t* registry_, const char* resource_name_, texture_resource_t** texture_resource_, uint16_t* out_texture_id_);

/**
 * @brief 指定IDのTexture Resourceの利用権を返却する。
 *
 * @param[in,out] registry_ 対象のRegistry
 * @param[in] texture_id_ 対象のTexture ID
 *
 * @pre registry_は有効なRegistryであること。
 * @pre callerは対象Resourceの利用権を保持していること。
 * @pre callerは返却する利用権に基づくborrowの利用を終了していること。
 *
 * @post 成功時、Reference Countを1減少させる。
 * @post Reference Countが0になった場合、ResourceとResource Nameを破棄し、登録を解除する。
 * @post 回復可能な失敗時、登録状態とReference Countは変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 利用権返却成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数またはTexture IDの範囲不正
 * @retval RESOURCE_REGISTRY_BAD_OPERATION Texture IDが未登録
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED データの整合性異常
 */
resource_registry_result_t texture_registry_release(texture_registry_t* registry_, uint16_t texture_id_);

/**
 * @brief Texture RegistryのCanonical Validityを検証する。
 *
 * @param[in] registry_ 検証対象のRegistry
 *
 * @pre 非NULLのregistry_を指定する場合、Registry本体とEntry配列は読み取り可能であること。
 *
 * @retval true Registryおよび全EntryがCanonical Invariantを満たす
 * @retval false Canonical Invariantを満たさない
 *
 * @note Resource NameのEntry間一意性およびRegistryのbacking storageのAllocation Validityは検証しない。
 */
bool texture_registry_is_valid(const texture_registry_t* registry_);

#ifdef __cplusplus
}
#endif
#endif
