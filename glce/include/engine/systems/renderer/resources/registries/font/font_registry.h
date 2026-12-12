// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_FONT_FONT_REGISTRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_REGISTRIES_FONT_FONT_REGISTRY_H

/**
 * @ingroup renderer
 * @file font_registry.h
 * @author chocolate-pie24
 * @brief Font Resourceの登録、検索および利用権管理を提供する。
 *
 * @par Module Boundary Contract
 * - RegistryはTexture Resourceを所有し、Font Atlas Assetをborrowする。
 * - Font Atlas AssetのポインタをResource Identityとして使用する。
 * - Font IDはRegistry内でのみ有効であり、登録解除後に再利用される場合がある。
 * - 利用権を取得したcallerはrelease()によって返却する責務を持つ。
 * - Borrowed Resourceは利用権の有効期間内でのみ使用できる。
 * - Registry本体とEntry配列のstorageはSubsystem Allocatorが管理する。
 * - callerはRegistryの利用期間中、Subsystem AllocatorのLifetimeを保証する。
 * - callerは登録期間中、Font Atlas AssetのLifetimeを保証する。
 * - callerはTexture Resourceの破棄完了までBackend ContextのLifetimeを保証する。
 */
#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

/**
 * @brief Font ResourceをReference Countによって管理するRegistry。
 */
typedef struct font_registry font_registry_t;

typedef struct font_atlas_asset font_atlas_asset_t;
typedef struct texture_resource texture_resource_t;
typedef struct subsystem_allocator subsystem_allocator_t;

/**
 * @brief 指定容量のFont Registryを生成する。
 *
 * @param[in] max_font_count_ 最大登録数
 * @param[in,out] allocator_ Registryのstorageを提供するSubsystem Allocator
 * @param[out] out_registry_ 生成したRegistryの格納先
 *
 * @pre max_font_count_は1以上UINT16_MAX以下であること。
 * @pre allocator_は有効なSubsystem Allocatorであること。
 * @pre out_registry_は非NULLであり、*out_registry_はNULLであること。
 *
 * @post 成功時、すべてのEntryは未登録状態となる。
 * @post 回復可能な失敗時、Allocatorのallocation stateと出力先は変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 生成成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_REGISTRY_BAD_OPERATION 出力先の初期状態不正、またはAllocatorの操作条件不成立
 * @retval RESOURCE_REGISTRY_NO_MEMORY メモリ確保失敗
 * @retval RESOURCE_REGISTRY_OVERFLOW 算術Overflow
 * @retval RESOURCE_REGISTRY_LIMIT_EXCEEDED Allocatorのリソース上限超過
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED データの整合性異常、またはAllocatorのRollback失敗
 * @retval RESOURCE_REGISTRY_UNDEFINED_ERROR 未定義のエラー
 */
resource_registry_result_t font_registry_create(size_t max_font_count_, subsystem_allocator_t* allocator_, font_registry_t** out_registry_);

/**
 * @brief Reference Countに関係なく、登録済みResourceをすべて解放する。
 *
 * @param[in,out] registry_ 終了処理対象のRegistry
 *
 * @pre registry_は有効なRegistryであること。
 * @pre callerはすべてのBorrowed Resourceの利用を終了していること。
 *
 * @post 正常終了時、Registry、Font ID、利用権およびborrowは無効となる。
 * @post Font Atlas Assetは破棄されない。
 * @post Registry本体とEntry配列のstorageは解放されない。
 */
void font_registry_deinitialize(font_registry_t* registry_);

/**
 * @brief 指定されたFont Atlas Assetが登録済みであるか確認する。
 *
 * @param[in] registry_ 検索対象のRegistry
 * @param[in] asset_ 検索対象のFont Atlas Asset
 * @param[out] out_exists_ 登録状態の格納先
 *
 * @pre registry_は有効なRegistryであること。
 * @pre asset_は有効なFont Atlas Assetであること。
 * @pre out_exists_は書き込み可能であること。
 *
 * @post 成功時、登録済みであればtrue、未登録であればfalseを出力する。
 * @post Reference Countは変更されない。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 検索成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED Registryの整合性異常
 */
resource_registry_result_t font_registry_exists(const font_registry_t* registry_, const font_atlas_asset_t* asset_, bool* out_exists_);

/**
 * @brief 指定されたFont IDに対応するFont Atlas Assetを取得する。
 *
 * @param[in] registry_ Font Registry
 * @param[in] font_id_ 取得対象のFont ID
 *
 * @pre registry_は有効なFont Registryであること。
 * @pre font_id_は登録済みのFont IDであること。
 *
 * @post 所有権およびReference Countは変更されない。
 *
 * @return 成功時はFont Atlas AssetへのBorrowed Pointer、失敗時はNULL。
 */
const font_atlas_asset_t* font_registry_atlas_asset_get(const font_registry_t* registry_, uint16_t font_id_);

/**
 * @brief 指定されたFont IDに対応するTexture Resourceを取得する。
 *
 * @param[in] registry_ Font Registry
 * @param[in] font_id_ 取得対象のFont ID
 *
 * @pre registry_は有効なFont Registryであること。
 * @pre font_id_は登録済みのFont IDであること。
 *
 * @post 所有権およびReference Countは変更されない。
 *
 * @return 成功時はTexture ResourceへのBorrowed Pointer、失敗時はNULL。
 */
const texture_resource_t* font_registry_texture_resource_get(const font_registry_t* registry_, uint16_t font_id_);

/**
 * @brief 登録済みFont Atlas Assetの利用権を取得する。
 *
 * @param[in,out] registry_ Font Registry
 * @param[in] asset_ 取得対象のFont Atlas Asset
 * @param[out] out_font_id_ Font IDの格納先
 *
 * @pre registry_は有効なFont Registryであること。
 * @pre asset_は登録済みのFont Atlas Assetであること。
 * @pre out_font_id_は書き込み可能であること。
 *
 * @post 成功時、Reference Countが1増加し、対応するFont IDを出力する。
 * @post 失敗時、Registryおよび出力先は変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 利用権取得成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_REGISTRY_BAD_OPERATION Font Atlas Assetが未登録
 * @retval RESOURCE_REGISTRY_LIMIT_EXCEEDED Reference Countの上限超過
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED Registryの整合性異常
 */
resource_registry_result_t font_registry_acquire(font_registry_t* registry_, const font_atlas_asset_t* asset_, uint16_t* out_font_id_);

/**
 * @brief Font Atlas Assetと対応するTexture Resourceを登録する。
 *
 * @param[in,out] registry_ Font Registry
 * @param[in] asset_ 登録対象のFont Atlas Asset
 * @param[in,out] texture_resource_ 登録対象のTexture Resource
 * @param[out] out_font_id_ Font IDの格納先
 *
 * @pre registry_は有効なFont Registryであること。
 * @pre asset_は有効かつ未登録のFont Atlas Assetであること。
 * @pre texture_resource_は非NULLであり、*texture_resource_はasset_に対応する有効なTexture Resourceであること。
 * @pre callerはTexture Resourceの所有権を保有していること。
 * @pre out_font_id_は書き込み可能であること。
 *
 * @post 成功時、Font Atlas AssetをBorrowed Resourceとして登録する。
 * @post 成功時、Texture Resourceの所有権をRegistryへ移譲し、*texture_resource_をNULLにする。
 * @post 成功時、Reference Countを1に初期化し、Font IDを出力する。
 * @post DATA_CORRUPTED以外の失敗時、Registryおよび出力先は変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 登録成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正、またはTexture Resourceの整合性異常
 * @retval RESOURCE_REGISTRY_BAD_OPERATION *texture_resource_がNULL、またはFont Atlas Assetが登録済み
 * @retval RESOURCE_REGISTRY_LIMIT_EXCEEDED Registryの登録数上限超過
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED Registryの整合性異常
 */
resource_registry_result_t font_registry_register(font_registry_t* registry_, const font_atlas_asset_t* asset_, texture_resource_t** texture_resource_, uint16_t* out_font_id_);

/**
 * @brief 指定されたFont IDの利用権を返却する。
 *
 * @param[in,out] registry_ Font Registry
 * @param[in] font_id_ 利用権返却対象のFont ID
 *
 * @pre registry_は有効なFont Registryであること。
 * @pre font_id_は登録済みのFont IDであること。
 * @pre callerは対象Resourceの利用権を保有していること。
 *
 * @post 成功時、Reference Countが1減少する。
 * @post Reference Countが0になった場合、Texture Resourceを破棄し、登録を解除する。
 * @post Font Atlas Asset自体は破棄されない。
 * @post 失敗時、Registryは変更されない。
 *
 * @retval RESOURCE_REGISTRY_SUCCESS 利用権返却成功
 * @retval RESOURCE_REGISTRY_INVALID_ARGUMENT 引数不正、またはFont IDの範囲不正
 * @retval RESOURCE_REGISTRY_BAD_OPERATION Font IDが未登録
 * @retval RESOURCE_REGISTRY_DATA_CORRUPTED Registryの整合性異常
 */
resource_registry_result_t font_registry_release(font_registry_t* registry_, uint16_t font_id_);

/**
 * @brief Font Registryおよび全Entryの整合性を検証する。
 *
 * @param[in] registry_ 検証対象のFont Registry
 *
 * @pre registry_が非NULLの場合、RegistryおよびEntry配列は読み取り可能であること。
 *
 * @retval true Registryおよび全Entryが有効
 * @retval false RegistryまたはEntryが無効
 */
bool font_registry_is_valid(const font_registry_t* registry_);

#ifdef __cplusplus
}
#endif
#endif
