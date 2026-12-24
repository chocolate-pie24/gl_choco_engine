// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @ingroup renderer
 *
 * @file renderer_backend_texture_vtable.h
 * @author chocolate-pie24
 * @brief Texture操作に関するRenderer BackendのStrategy Interfaceを定義する。
 *
 * @section renderer_backend_texture_vtable_boundary_contract Module Boundary Contract
 *
 * - Texture管理Objectの生成および破棄はConcrete側が行う。
 * - Texture Unit IndexはTexture管理Objectの属性ではなく、Bind / Unbind時に指定する。
 * - Texture Unit Indexは0始まりとし、描画用途に関する意味付けは上位Moduleが行う。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_VTABLES_RENDERER_BACKEND_TEXTURE_VTABLE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_VTABLES_RENDERER_BACKEND_TEXTURE_VTABLE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"

typedef struct texture_gpu_config texture_gpu_config_t;

typedef renderer_backend_result_t (*pfn_renderer_texture_create)(const texture_gpu_config_t* config_, renderer_backend_texture_t** out_texture_handle_);
typedef void (*pfn_renderer_texture_destroy)(renderer_backend_texture_t** texture_handle_);
typedef renderer_backend_result_t (*pfn_renderer_texture_bind)(const renderer_backend_texture_t* texture_handle_, int32_t texture_unit_index_);
typedef renderer_backend_result_t (*pfn_renderer_texture_unbind)(const renderer_backend_texture_t* texture_handle_, int32_t texture_unit_index_);
typedef renderer_backend_result_t (*pfn_renderer_texture_pixel_upload)(const renderer_backend_texture_t* texture_handle_, int32_t width_, int32_t height_, const uint8_t* pixels_);
typedef bool (*pfn_renderer_texture_is_valid)(const renderer_backend_texture_t* texture_handle_);

/**
 * @brief Texture操作をGraphics APIごとに差し替えるための仮想関数テーブル。
 */
typedef struct renderer_texture_vtable {
    /**
     * @brief Texture管理Objectおよび対応するGPU Resourceを生成する。
     *
     * @param[in] config_ Texture生成設定
     * @param[out] out_texture_handle_ Texture管理Objectの格納先
     *
     * @pre config_は有効なTexture生成設定であること。
     * @pre out_texture_handle_は非NULLであり、*out_texture_handle_はNULLであること。
     *
     * @post 成功時、Texture管理Objectの所有権をcallerへ移譲する。
     * @post Pixel DataはUploadされない。
     * @post 失敗時、出力先は変更されない。
     *
     * @retval RENDERER_BACKEND_SUCCESS 生成処理成功
     * @retval RENDERER_BACKEND_INVALID_ARGUMENT 引数または生成設定不正
     * @retval RENDERER_BACKEND_BAD_OPERATION 操作条件不成立
     * @retval RENDERER_BACKEND_NO_MEMORY メモリ確保失敗
     * @retval RENDERER_BACKEND_LIMIT_EXCEEDED リソース管理上限超過
     * @retval RENDERER_BACKEND_OVERFLOW 算術Overflow
     * @retval RENDERER_BACKEND_DATA_CORRUPTED 内部データの整合性異常
     */
    pfn_renderer_texture_create renderer_texture_create;

    /**
     * @brief Texture管理Objectおよび対応するGPU Resourceを破棄する。
     *
     * @param[in,out] texture_handle_ 破棄対象のTexture管理Objectの格納先
     *
     * @pre 破棄対象が存在する場合、callerはその所有権を保有していること。
     *
     * @post 破棄処理後、*texture_handle_はNULLになる。
     *
     * @note texture_handle_または*texture_handle_がNULLの場合は何もしない。
     * @note GPU Resourceの削除結果および管理Objectの解放結果は通知しない。
     */
    pfn_renderer_texture_destroy renderer_texture_destroy;

    /**
     * @brief 指定されたTexture UnitにTextureをBindする。
     *
     * @param[in] texture_handle_ Bind対象のTexture管理Object
     * @param[in] texture_unit_index_ 0始まりのTexture Unit Index
     *
     * @pre texture_handle_は有効なTexture管理Objectであること。
     * @pre texture_unit_index_はGraphics APIがサポートする範囲内であること。
     *
     * @post 成功時、指定されたTexture UnitへのTexture Bindingが要求される。
     *
     * @retval RENDERER_BACKEND_SUCCESS Bind処理成功
     * @retval RENDERER_BACKEND_INVALID_ARGUMENT 引数不正
     * @retval RENDERER_BACKEND_DATA_CORRUPTED Texture管理Objectの整合性異常
     */
    pfn_renderer_texture_bind renderer_texture_bind;

    /**
     * @brief 指定されたTexture UnitのTexture Bindingを解除する。
     *
     * @param[in] texture_handle_ Texture管理Object
     * @param[in] texture_unit_index_ 0始まりのTexture Unit Index
     *
     * @pre texture_handle_は有効なTexture管理Objectであること。
     * @pre texture_unit_index_はGraphics APIがサポートする範囲内であること。
     *
     * @post 成功時、指定されたTexture UnitのTexture Binding解除が要求される。
     *
     * @retval RENDERER_BACKEND_SUCCESS Unbind処理成功
     * @retval RENDERER_BACKEND_INVALID_ARGUMENT 引数不正
     * @retval RENDERER_BACKEND_DATA_CORRUPTED Texture管理Objectの整合性異常
     */
    pfn_renderer_texture_unbind renderer_texture_unbind;

    /**
     * @brief TextureへPixel DataをUploadする。
     *
     * @param[in] texture_handle_ Upload対象のTexture管理Object
     * @param[in] width_ 画像の幅
     * @param[in] height_ 画像の高さ
     * @param[in] pixels_ Upload対象のPixel Data
     *
     * @pre texture_handle_は有効なTexture管理Objectであること。
     * @pre 対象TextureはUpload可能なBinding状態であること。
     * @pre width_およびheight_は正数であること。
     * @pre pixels_は画像サイズおよびTexture Formatに対応する読み取り可能な領域を指すこと。
     *
     * @post 成功時、Pixel DataのUploadが要求される。
     * @post Pixel Dataの所有権は変更されない。
     *
     * @retval RENDERER_BACKEND_SUCCESS Upload処理成功
     * @retval RENDERER_BACKEND_INVALID_ARGUMENT 引数不正
     * @retval RENDERER_BACKEND_DATA_CORRUPTED Texture管理Objectの整合性異常
     */
    pfn_renderer_texture_pixel_upload renderer_texture_pixel_upload;

    /**
     * @brief Concrete側Texture管理Objectの整合性を検証する。
     *
     * @param[in] texture_handle_ 検証対象のTexture管理Object
     *
     * @retval true Texture管理Objectが有効
     * @retval false Texture管理Objectが無効
     *
     * @note GPU Resourceの存在およびBinding状態は検証しない。
     */
    pfn_renderer_texture_is_valid renderer_texture_is_valid;
} renderer_texture_vtable_t;

#ifdef __cplusplus
}
#endif
#endif
