// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_FONT_FONT_PIPELINE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_FONT_FONT_PIPELINE_H

/** @ingroup renderer
 *
 * @file font_pipeline.h
 * @author chocolate-pie24
 * @brief Font ResourceのImportおよび利用権返却を提供する。
 *
 * @section font_pipeline_boundary_contract Module Boundary Contract
 *
 * - Font Atlas AssetのPointer IdentityによってResourceを識別する。
 * - 登録済みのFont Atlas AssetをImportした場合、既存Resourceの利用権を取得する。
 * - 未登録の場合、Texture Resourceを生成し、Font Registryへ登録する。
 * - Font Atlas Assetの所有権は取得しない。
 * - 生成したTexture Resourceの所有権は登録時にFont Registryへ移譲する。
 * - Importに成功したcallerは、取得した利用権を返却する責務を持つ。
 * - Font Atlas AssetはRegistryへの登録期間中、有効であること。
 */
#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct renderer_backend_context renderer_backend_context_t;
typedef struct font_registry font_registry_t;
typedef struct font_atlas_asset font_atlas_asset_t;

/**
 * @brief Font Atlas AssetをImportし、Font Resourceの利用権を取得する。
 *
 * @param[in] backend_context_ Renderer Backend Context
 * @param[in,out] registry_ Font Registry
 * @param[in] asset_ Import対象のFont Atlas Asset
 * @param[out] out_font_id_ Font IDの格納先
 *
 * @pre backend_context_は有効なRenderer Backend Contextであること。
 * @pre registry_は有効なFont Registryであること。
 * @pre asset_は有効なFont Atlas Assetであること。
 * @pre out_font_id_は書き込み可能であること。
 *
 * @post 成功時、Font Resourceの利用権を取得し、Font IDを出力する。
 * @post Font Atlas Assetの所有権は変更されない。
 * @post DATA_CORRUPTED以外の失敗時、Registryおよび出力先は変更されない。
 *
 * @retval RESOURCE_PIPELINE_SUCCESS Import成功
 * @retval RESOURCE_PIPELINE_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_PIPELINE_BAD_OPERATION 下位Moduleの操作条件不成立
 * @retval RESOURCE_PIPELINE_NO_MEMORY メモリ確保失敗
 * @retval RESOURCE_PIPELINE_LIMIT_EXCEEDED 登録数またはReference Count等の上限超過
 * @retval RESOURCE_PIPELINE_OVERFLOW 算術Overflow
 * @retval RESOURCE_PIPELINE_RUNTIME_ERROR 実行時エラー
 * @retval RESOURCE_PIPELINE_DATA_CORRUPTED データの整合性異常
 * @retval RESOURCE_PIPELINE_UNDEFINED_ERROR 未定義のエラー
 */
resource_pipeline_result_t font_pipeline_import(const renderer_backend_context_t* backend_context_, font_registry_t* registry_, const font_atlas_asset_t* asset_, uint16_t* out_font_id_);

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
 *
 * @retval RESOURCE_PIPELINE_SUCCESS 利用権返却成功
 * @retval RESOURCE_PIPELINE_INVALID_ARGUMENT 引数不正、またはFont IDの範囲不正
 * @retval RESOURCE_PIPELINE_BAD_OPERATION Font IDが未登録
 * @retval RESOURCE_PIPELINE_DATA_CORRUPTED Registryの整合性異常
 */
resource_pipeline_result_t font_pipeline_release(font_registry_t* registry_, uint16_t font_id_);

#ifdef __cplusplus
}
#endif
#endif
