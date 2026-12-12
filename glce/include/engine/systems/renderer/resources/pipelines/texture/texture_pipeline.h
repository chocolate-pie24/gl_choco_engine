// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @file texture_pipeline.h
 * @author chocolate-pie24
 * @brief Texture ResourceのImportおよび利用権の返却を提供する。
 *
 * @par Module Boundary Contract
 * - Resource NameをResourceの識別子として使用する。
 * - 同名Resourceが登録済みの場合、既存Resourceの利用権を取得する。
 * - 新規生成したTexture Resourceの所有権はRegistryへ移譲する。
 * - CPU側Pixel DataはUpload後に解放し、保持しない。
 * - 新規TextureのFilteringはNEAREST、WrappingはCLAMP_TO_EDGEとする。
 * - callerはTexture Resourceの破棄完了までBackend ContextのLifetimeを保証する。
 * - callerは取得した利用権を返却する責務を持つ。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_TEXTURE_TEXTURE_PIPELINE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_PIPELINES_TEXTURE_TEXTURE_PIPELINE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

typedef struct renderer_backend_context renderer_backend_context_t;
typedef struct texture_registry texture_registry_t;

/**
 * @brief BMPファイルからTexture ResourceをImportする。
 *
 * @param[in] backend_context_ Renderer Backend Context
 * @param[in,out] registry_ 登録先のTexture Registry
 * @param[in] resource_name_ Resource Name
 * @param[in] texture_fullpath_ BMPファイルのパス
 * @param[out] out_texture_id_ Texture IDの格納先
 *
 * @pre backend_context_とregistry_は有効であること。
 * @pre resource_name_とtexture_fullpath_は空でないNUL終端文字列であること。
 * @pre out_texture_id_は書き込み可能であること。
 *
 * @post 未登録の場合、BMPからTexture Resourceを生成して登録する。
 * @post 登録済みの場合、BMPファイルを読み込まず既存Resourceを使用する。
 * @post 成功時、利用権を1つ取得し、Texture IDを出力する。
 * @post 回復可能な失敗時、一時Resourceは解放され、Registryの登録状態とReference Countは変更されない。
 * @post 失敗時、*out_texture_id_は変更されない。
 *
 * @retval RESOURCE_PIPELINE_SUCCESS Import成功
 * @retval RESOURCE_PIPELINE_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_PIPELINE_BAD_OPERATION APIの操作条件不成立
 * @retval RESOURCE_PIPELINE_NO_MEMORY メモリ確保失敗
 * @retval RESOURCE_PIPELINE_RUNTIME_ERROR 実行時エラー
 * @retval RESOURCE_PIPELINE_OVERFLOW 算術Overflow
 * @retval RESOURCE_PIPELINE_LIMIT_EXCEEDED リソース上限超過
 * @retval RESOURCE_PIPELINE_FILE_OPEN_ERROR ファイルOpen失敗
 * @retval RESOURCE_PIPELINE_FILE_READ_ERROR ファイル読み込み失敗
 * @retval RESOURCE_PIPELINE_UNSUPPORTED_FILE 非対応のファイル形式
 * @retval RESOURCE_PIPELINE_DATA_CORRUPTED データの整合性異常
 * @retval RESOURCE_PIPELINE_UNDEFINED_ERROR 未定義のエラー
 */
resource_pipeline_result_t texture_pipeline_import_from_bmp(const renderer_backend_context_t* backend_context_, texture_registry_t* registry_, const char* resource_name_, const char* texture_fullpath_, uint16_t* out_texture_id_);

/**
 * @brief 指定RGB値から32 x 32 Pixelの単色Texture ResourceをImportする。
 *
 * @param[in] backend_context_ Renderer Backend Context
 * @param[in,out] registry_ 登録先のTexture Registry
 * @param[in] resource_name_ Resource Name
 * @param[in] red_ Red Channel値
 * @param[in] green_ Green Channel値
 * @param[in] blue_ Blue Channel値
 * @param[out] out_texture_id_ Texture IDの格納先
 *
 * @pre backend_context_とregistry_は有効であること。
 * @pre resource_name_は空でないNUL終端文字列であること。
 * @pre out_texture_id_は書き込み可能であること。
 *
 * @post 未登録の場合、指定RGB値のRGB8 Texture Resourceを生成して登録する。
 * @post 登録済みの場合、指定RGB値に関係なく既存Resourceを使用する。
 * @post 成功時、利用権を1つ取得し、Texture IDを出力する。
 * @post 回復可能な失敗時、一時Resourceは解放され、Registryの登録状態とReference Countは変更されない。
 * @post 失敗時、*out_texture_id_は変更されない。
 *
 * @retval RESOURCE_PIPELINE_SUCCESS Import成功
 * @retval RESOURCE_PIPELINE_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_PIPELINE_BAD_OPERATION APIの操作条件不成立
 * @retval RESOURCE_PIPELINE_NO_MEMORY メモリ確保失敗
 * @retval RESOURCE_PIPELINE_RUNTIME_ERROR 実行時エラー
 * @retval RESOURCE_PIPELINE_OVERFLOW 算術Overflow
 * @retval RESOURCE_PIPELINE_LIMIT_EXCEEDED リソース上限超過
 * @retval RESOURCE_PIPELINE_DATA_CORRUPTED データの整合性異常
 * @retval RESOURCE_PIPELINE_UNDEFINED_ERROR 未定義のエラー
 */
resource_pipeline_result_t texture_pipeline_import_from_solid_color(const renderer_backend_context_t* backend_context_, texture_registry_t* registry_, const char* resource_name_, uint8_t red_, uint8_t green_, uint8_t blue_, uint16_t* out_texture_id_);

/**
 * @brief Texture Resourceの利用権を1つ返却する。
 *
 * @param[in,out] registry_ 対象のTexture Registry
 * @param[in] texture_id_ 対象のTexture ID
 *
 * @pre registry_は有効であること。
 * @pre callerは対象Resourceの利用権を保持していること。
 * @pre callerは返却する利用権に基づくborrowの利用を終了していること。
 *
 * @post 成功時、Reference Countを1減少させる。
 * @post Reference Countが0になった場合、Resourceを破棄して登録を解除する。
 * @post 回復可能な失敗時、登録状態とReference Countは変更されない。
 *
 * @retval RESOURCE_PIPELINE_SUCCESS 利用権返却成功
 * @retval RESOURCE_PIPELINE_INVALID_ARGUMENT 引数不正、またはTexture IDの範囲不正
 * @retval RESOURCE_PIPELINE_BAD_OPERATION 指定されたTexture IDが未登録
 * @retval RESOURCE_PIPELINE_DATA_CORRUPTED Registryの整合性異常
 */
resource_pipeline_result_t texture_pipeline_release(texture_registry_t* registry_, uint16_t texture_id_);

#ifdef __cplusplus
}
#endif
#endif
