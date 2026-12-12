// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @file texture_resource.h
 * @brief Texture Resourceの生成・破棄・Binding操作およびPixel Layoutの検証・サイズ計算を提供する。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_TEXTURES_TEXTURE_RESOURCE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_TEXTURES_TEXTURE_RESOURCE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Backend Textureを所有するTexture Resource。
 */
typedef struct texture_resource texture_resource_t;

typedef struct renderer_backend_context renderer_backend_context_t;
typedef struct texture_gpu_config texture_gpu_config_t;

/**
 * @brief Texture関連APIの処理結果。
 */
typedef enum {
    TEXTURE_SUCCESS = 0,
    TEXTURE_INVALID_ARGUMENT,
    TEXTURE_RUNTIME_ERROR,
    TEXTURE_NO_MEMORY,
    TEXTURE_LIMIT_EXCEEDED,
    TEXTURE_BAD_OPERATION,
    TEXTURE_DATA_CORRUPTED,
    TEXTURE_OVERFLOW,
    TEXTURE_UNDEFINED_ERROR,
} texture_result_t;

/**
 * @brief Paddingを含まないPixel DataのLayout情報。
 */
typedef struct texture_pixel_layout {
    int32_t width;          /**< 画像の幅（Pixel数） */
    int32_t height;         /**< 画像の高さ（Pixel数） */
    uint8_t channel_count;  /**< PixelあたりのChannel数 */
} texture_pixel_layout_t;

/**
 * @brief Pixel DataをGPUへUploadし、Texture Resourceを生成する。
 *
 * @param[in] backend_context_ Renderer Backend Context
 * @param[in] config_ TextureのGPU設定
 * @param[in] width_ 画像の幅（Pixel数）
 * @param[in] height_ 画像の高さ（Pixel数）
 * @param[in] pixels_ UploadするPixel Data
 * @param[out] out_texture_resource_ 生成したResourceの格納先
 *
 * @pre backend_context_はResourceの生存期間中、有効であること。
 * @pre config_は有効なGPU設定であること。
 * @pre width_およびheight_は正数であること。
 * @pre pixels_はGPU設定と画像サイズに対応する読み取り可能な領域を指すこと。
 * @pre out_texture_resource_は非NULLであり、*out_texture_resource_はNULLであること。
 *
 * @post 成功時、生成したResourceの所有権を呼び出し側へ移譲する。
 * @post pixels_の所有権は変更されず、Resource内部にも保持されない。
 * @post 成功時、Texture Unit 0はUnbindされた状態となる。
 * @post 失敗時、*out_texture_resource_は変更されない。
 *
 * @retval TEXTURE_SUCCESS 生成成功
 * @retval TEXTURE_INVALID_ARGUMENT 引数不正
 * @retval TEXTURE_BAD_OPERATION 操作条件不成立
 * @retval TEXTURE_NO_MEMORY メモリ確保失敗
 * @retval TEXTURE_LIMIT_EXCEEDED リソース上限超過
 * @retval TEXTURE_OVERFLOW 算術Overflow
 * @retval TEXTURE_RUNTIME_ERROR 実行時エラー
 * @retval TEXTURE_DATA_CORRUPTED データの整合性異常
 * @retval TEXTURE_UNDEFINED_ERROR 未分類のエラー
 */
texture_result_t texture_resource_create(
    const renderer_backend_context_t* backend_context_,
    const texture_gpu_config_t* config_,
    int32_t width_,
    int32_t height_,
    const uint8_t* pixels_,
    texture_resource_t** out_texture_resource_);

/**
 * @brief Texture Resourceを破棄する。
 *
 * @param[in,out] texture_resource_ 破棄対象Resourceの所有ポインタ
 *
 * @pre 破棄対象が存在する場合、呼び出し側がその所有権を持ち、
 *      Resourceが有効であること。
 *
 * @post 正常に破棄された場合、*texture_resource_はNULLとなる。
 * @post Backend Contextは破棄されない。
 *
 * @note texture_resource_または*texture_resource_がNULLの場合は何も行わない。
 */
void texture_resource_destroy(texture_resource_t** texture_resource_);

/**
 * @brief Texture Resourceを指定されたTexture UnitにBindする。
 *
 * @param[in] texture_resource_ Bind対象のResource
 * @param[in] texture_unit_index_ Binding先のTexture Unit Index
 *
 * @pre texture_resource_は有効なResourceであること。
 * @pre texture_unit_index_はBackendで利用可能なTexture Unit Indexであること。
 *
 * @post 成功時、指定されたTexture UnitにResourceがBindされる。
 *
 * @retval TEXTURE_SUCCESS Bind成功
 * @retval TEXTURE_INVALID_ARGUMENT 引数不正
 * @retval TEXTURE_BAD_OPERATION 操作条件不成立
 * @retval TEXTURE_DATA_CORRUPTED データの整合性異常
 * @retval TEXTURE_RUNTIME_ERROR 実行時エラー
 * @retval TEXTURE_UNDEFINED_ERROR 未分類のエラー
 */
texture_result_t texture_resource_bind(const texture_resource_t* texture_resource_, int32_t texture_unit_index_);

/**
 * @brief 指定されたTexture UnitのTexture Bindingを解除する。
 *
 * @param[in] texture_resource_ Unbind対象のResource
 * @param[in] texture_unit_index_ Binding解除先のTexture Unit Index
 *
 * @pre texture_resource_は有効なResourceであること。
 * @pre texture_unit_index_はBackendで利用可能なTexture Unit Indexであること。
 *
 * @post 成功時、指定されたTexture UnitのTexture Bindingが解除される。
 *
 * @retval TEXTURE_SUCCESS Unbind成功
 * @retval TEXTURE_INVALID_ARGUMENT 引数不正
 * @retval TEXTURE_BAD_OPERATION 操作条件不成立
 * @retval TEXTURE_DATA_CORRUPTED データの整合性異常
 * @retval TEXTURE_RUNTIME_ERROR 実行時エラー
 * @retval TEXTURE_UNDEFINED_ERROR 未分類のエラー
 */
texture_result_t texture_resource_unbind(const texture_resource_t* texture_resource_, int32_t texture_unit_index_);

/**
 * @brief Texture ResourceのCanonical Validityを検証する。
 *
 * @param[in] texture_resource_ 検証対象のResource
 *
 * @pre 保持されている非NULLのBackend ContextのLifetimeが成立していること。
 *
 * @retval true Resourceが有効
 * @retval false Resourceが無効
 */
bool texture_resource_is_valid(const texture_resource_t* texture_resource_);

/**
 * @brief Pixel Layoutの妥当性を検証する。
 *
 * @param[in] layout_ 検証対象のPixel Layout
 *
 * @retval true 幅と高さが正数、Channel数が1、3、4のいずれかであり、
 *              Pixel DataのByte数がsize_tで表現可能
 * @retval false 上記条件を満たさない
 */
bool texture_pixel_layout_is_valid(texture_pixel_layout_t layout_);

/**
 * @brief Pixel LayoutからPixel DataのByte数を算出する。
 *
 * @param[in] layout_ Pixel Layout
 * @param[out] out_pixel_data_size_ 算出したByte数の格納先
 *
 * @pre 幅と高さは正数であること。
 * @pre Channel数は1、3、4のいずれかであること。
 * @pre out_pixel_data_size_は非NULLであること。
 *
 * @post 成功時、幅 × 高さ × Channel数を*out_pixel_data_size_に格納する。
 * @post 失敗時、*out_pixel_data_size_は変更されない。
 *
 * @retval TEXTURE_SUCCESS 算出成功
 * @retval TEXTURE_INVALID_ARGUMENT 引数不正
 * @retval TEXTURE_OVERFLOW 算術Overflow
 */
texture_result_t texture_pixel_layout_data_size_calculate(texture_pixel_layout_t layout_, size_t* out_pixel_data_size_);

#ifdef __cplusplus
}
#endif
#endif
