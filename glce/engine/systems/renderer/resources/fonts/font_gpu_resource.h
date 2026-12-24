// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @file font_gpu_resource.h
 * @author chocolate-pie24
 * @brief Font Atlas Assetから描画用Texture Resourceを生成・破棄する。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_FONTS_FONT_GPU_RESOURCE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_FONTS_FONT_GPU_RESOURCE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "engine/systems/renderer/resources/fonts/core/font_types.h"

typedef struct renderer_backend_context renderer_backend_context_t;
typedef struct font_atlas_asset font_atlas_asset_t;
typedef struct texture_resource texture_resource_t;

/**
 * @brief Font Atlas AssetからR8UI形式のTexture Resourceを生成する。
 *
 * @param[in] backend_context_ Renderer Backend Context
 * @param[in] asset_ Font Atlas Asset
 * @param[out] out_texture_resource_ 生成したTexture Resourceの格納先
 *
 * @pre backend_context_はTexture Resourceの生存期間中、有効であること。
 * @pre asset_は有効なFont Atlas Assetであること。
 * @pre out_texture_resource_は非NULLであり、*out_texture_resource_はNULLであること。
 *
 * @post 成功時、生成したTexture Resourceの所有権をcallerへ移譲する。
 * @post asset_の所有権および内容は変更されない。
 * @post 失敗時、*out_texture_resource_は変更されない。
 *
 * @note FilteringはNEAREST、WrappingはCLAMP_TO_EDGEとする。
 *
 * @retval FONT_SUCCESS 生成成功
 * @retval FONT_INVALID_ARGUMENT 引数不正、またはAtlasの画像サイズ不正
 * @retval FONT_BAD_OPERATION 出力先の初期状態不正、または下位Moduleの操作条件不成立
 * @retval FONT_NO_MEMORY メモリ確保失敗
 * @retval FONT_LIMIT_EXCEEDED リソース上限超過
 * @retval FONT_OVERFLOW 算術Overflow
 * @retval FONT_RUNTIME_ERROR 実行時エラー
 * @retval FONT_DATA_CORRUPTED データの整合性異常
 * @retval FONT_UNDEFINED_ERROR 未定義のエラー
 */
font_result_t font_gpu_resource_create(const renderer_backend_context_t* backend_context_, const font_atlas_asset_t* asset_, texture_resource_t** out_texture_resource_);

/**
 * @brief Font描画用Texture Resourceを破棄する。
 *
 * @param[in,out] texture_resource_ 破棄対象Resourceの所有ポインタ
 *
 * @pre 破棄対象が存在する場合、callerがその所有権を持ち、
 *      Resourceが有効であること。
 *
 * @post 正常に破棄された場合、*texture_resource_はNULLとなる。
 *
 * @note texture_resource_または*texture_resource_がNULLの場合は何も行わない。
 */
void font_gpu_resource_destroy(texture_resource_t** texture_resource_);

#ifdef __cplusplus
}
#endif

#endif
