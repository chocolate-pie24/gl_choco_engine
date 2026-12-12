// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @file bmp_loader.h
 * @author chocolate-pie24
 * @brief BMPファイルをGLCE内部形式のPixel Dataへ変換する。
 *
 * @par Module Boundary Contract
 * - BITMAPINFOHEADERを使用する24bit / 32bitの非圧縮BMPに対応する。
 * - Pixel DataはRGBまたはRGBAのChannel Orderへ変換する。
 * - Row Paddingを除去し、画像のOrientationをGLCE内部形式へ統一する。
 * - BMP LoaderはExternal Trust Boundaryとして動作する。
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_BMP_LOADER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_LOADERS_BMP_LOADER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"

typedef struct texture_pixel_layout texture_pixel_layout_t;

/**
 * @brief BMPファイルを読み込み、Pixel LayoutとPixel Dataを生成する。
 *
 * @param[in] fullpath_ BMPファイルのパス
 * @param[out] out_pixel_layout_ Pixel Layoutの格納先
 * @param[out] out_pixels_ Pixel Dataの格納先
 *
 * @pre fullpath_は空でないNUL終端文字列であること。
 * @pre out_pixel_layout_は書き込み可能であること。
 * @pre out_pixels_は非NULLであり、*out_pixels_はNULLであること。
 *
 * @post 成功時、有効なPixel Layoutと対応するPixel Dataを出力する。
 * @post 成功時、Pixel Dataの所有権をcallerへ移譲する。
 * @post callerは取得したPixel Dataをbmp_loader_pixels_destroy()で解放する責務を持つ。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval LOADER_SUCCESS 読み込み成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 * @retval LOADER_BAD_OPERATION 出力先の初期状態不正、または下位Moduleの操作条件不成立
 * @retval LOADER_NO_MEMORY メモリ確保失敗
 * @retval LOADER_LIMIT_EXCEEDED リソース上限超過
 * @retval LOADER_OVERFLOW 算術Overflow
 * @retval LOADER_FILE_OPEN_ERROR ファイルOpen失敗
 * @retval LOADER_UNSUPPORTED_FILE 非対応のBMP形式、またはBMPデータ不正
 * @retval LOADER_RUNTIME_ERROR ファイル操作等の実行時エラー
 * @retval LOADER_DATA_CORRUPTED データの整合性異常
 * @retval LOADER_UNDEFINED_ERROR 未定義のエラー
 */
loader_result_t bmp_loader_load(const char* fullpath_, texture_pixel_layout_t* out_pixel_layout_, uint8_t** out_pixels_);

/**
 * @brief BMP Loaderから取得したPixel Dataを破棄する。
 *
 * @param[in,out] pixels_ Pixel Dataの所有ポインタ
 *
 * @pre *pixels_が非NULLの場合、callerが所有するBMP Loader由来のPixel Dataであること。
 *
 * @post 正常に破棄された場合、*pixels_はNULLとなる。
 *
 * @note pixels_または*pixels_がNULLの場合は何も行わない。
 */
void bmp_loader_pixels_destroy(uint8_t** pixels_);

#ifdef __cplusplus
}
#endif
#endif
