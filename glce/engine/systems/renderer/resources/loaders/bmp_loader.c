// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

// TODO: bit_countが24, 32のみを許容する部分と、4, 8, 16も許容する部分があり、統一できないので統一する
#include "engine/systems/renderer/resources/loaders/bmp_loader.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/buffer_utils/buffer_utils.h"

#include "engine/io_utils/fs_stream.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/core/loader_err_utils.h"
#include "engine/systems/renderer/resources/textures/texture_resource.h"

// ============================================================
// Private Type Definitions
// ============================================================
/**
 * @brief BMP Headerの検証結果。
 */
typedef enum {
    BMP_FILE_VALID,                 /**< BMPファイル有効 */
    BMP_FILE_INVALID_BF_TYPE,       /**< bfType異常 */
    BMP_FILE_INVALID_BF_RESERVED,   /**< bfReserved1(or2)異常 */
    BMP_FILE_INVALID_BF_SIZE,       /**< bfSize異常 */
    BMP_FILE_INVALID_BF_OFF_BITS,   /**< bfOffBits異常 */
    BMP_FILE_INVALID_BI_SIZE,       /**< biSize異常  */
    BMP_FILE_INVALID_BI_PLANES,     /**< biPlanes異常 */
    BMP_FILE_INVALID_COMPRESSION,   /**< biCompression異常 */
    BMP_FILE_INVALID_HEIGHT,        /**< biHeight異常 */
    BMP_FILE_INVALID_WIDTH,         /**< biWidth異常 */
    BMP_FILE_INVALID_CHANNEL_COUNT, /**< チャンネルカウント異常 */
    BMP_FILE_UNDEFINED,             /**< 未定義エラー */
} bmp_invalid_reason_t;

/**
 * @brief BMP File Headerの解析結果。
 * @note 参考: https://qiita.com/ImagingSolAkira/items/30fd3727afa3076b8050
 */
typedef struct file_header {
    uint16_t bf_type;       /**< bfType: ファイルタイプ。必ず "BM" (0x4D42), offset = 0 */
    uint16_t bf_reserved1;  /**< bfReserved1: 予約領域 (通常 0), offset = 6 */
    uint16_t bf_reserved2;  /**< bfReserved2: 予約領域 (通常 0), offset = 8 */

    uint32_t bf_size;       /**< bfSize ファイル全体のサイズ (バイト), offset = 2 */
    uint32_t bf_off_bits;   /**< bfOffBits: ファイル先頭からピクセルデータの開始位置までのオフセット(バイト), offset = 10 */
} file_header_t;

/**
 * @brief BMP Information Headerの解析結果。
 * @note 参考: https://qiita.com/ImagingSolAkira/items/30fd3727afa3076b8050
 */
typedef struct info_header {
    uint32_t bi_size;               /**< biSize: このヘッダーのサイズ(バイト)。通常40(0x28), offset = 14  */
    int32_t bi_width;               /**< biWidth: 画像の幅(ピクセル), offset = 18 */
    int32_t bi_height;              /**< biHeight: 画像の高さ(ピクセル), 正の値: ボトムアップ形式(左下原点), 負の値: トップダウン形式(左上原点)  offset = 22 */
    uint32_t bi_compression;        /**< biCompression: 圧縮形式, offset = 30 */
    uint32_t bi_size_image;         /**< biSizeImage: ピクセルデータ部分のサイズ (バイト), offset = 34 */
    int32_t bi_x_pels_per_meter;    /**< biXPelsPerMeter: 水平解像度 (ピクセル/メートル)。通常 0, offset = 38 */
    int32_t bi_y_pels_per_meter;    /**< biYPelsPerMeter: 垂直解像度 (ピクセル/メートル)。通常 0, offset = 42 */
    uint32_t bi_clr_used;           /**< biClrUsed: カラーパレット内の色数, offset = 46 */
    uint32_t bi_clr_important;      /**< biClrImportant: 重要な色の数。0の場合、全ての色が重要, offset = 50 */

    uint16_t bi_planes;             /**< biPlanes: プレーン数(常に 1), offset = 26 */
    uint16_t bi_bit_count;          /**< biBitCount: 1ピクセルあたりのビット数(色深度)。1, 4, 8, 16, 24, 32 など, offset = 28 */
} info_header_t;

/**
 * @brief BMP Headerから算出したPixel DataのLayout情報。
 *
 * @note widthとheightは正数であり、stride >= raw_data_sizeが成立する。
 * @note pixel_sizeはstride * heightに等しく、
 *       file_size - pixel_offset以下である。
 */
typedef struct pixel_layout {
    size_t file_size;               /**< Header上のファイルサイズ（Byte） */
    size_t pixel_size;              /**< Paddingを含むPixel Dataのサイズ（Byte） */

    size_t stride;                  /**< Paddingを含む1行のサイズ（Byte） */
    size_t raw_data_size;           /**< Paddingを含まない1行のサイズ（Byte） */
    uint32_t pixel_offset;          /**< Pixel Dataの開始Offset */

    int32_t width;                  /**< 画像の幅（Pixel数） */
    int32_t height;                 /**< 画像の高さ（Pixel数） */
    uint16_t bit_count;             /**< PixelあたりのBit数 */

    bool requires_vertical_flip;    /**< 垂直反転の要否 */
} bmp_pixel_layout_t;

// ============================================================
// Private Constants
// ============================================================
static const char* const invalid_bmp_file_reason_valid = "valid BMP file";                      /**< 無効なBMPファイルの原因文字列(BMPファイル有効) */
static const char* const invalid_bmp_file_reason_bf_type = "invalid bfType";                    /**< 無効なBMPファイルの原因文字列(bfType異常) */
static const char* const invalid_bmp_file_reason_bf_reserved = "invalid bfReserved field";      /**< 無効なBMPファイルの原因文字列(bfReserved異常) */
static const char* const invalid_bmp_file_reason_bf_size = "invalid bfSize";                    /**< 無効なBMPファイルの原因文字列(bfSize異常) */
static const char* const invalid_bmp_file_reason_bf_off_bits = "invalid bfOffBits";             /**< 無効なBMPファイルの原因文字列(bfOffBits異常) */
static const char* const invalid_bmp_file_reason_bi_size = "invalid biSize";                    /**< 無効なBMPファイルの原因文字列(biSize異常) */
static const char* const invalid_bmp_file_reason_bi_planes = "invalid biPlanes";                /**< 無効なBMPファイルの原因文字列(biPlanes異常) */
static const char* const invalid_bmp_file_reason_compression = "invalid biCompression";         /**< 無効なBMPファイルの原因文字列(biCompression異常) */
static const char* const invalid_bmp_file_reason_height = "invalid biHeight";                   /**< 無効なBMPファイルの原因文字列(biHeight異常) */
static const char* const invalid_bmp_file_reason_width = "invalid biWidth";                     /**< 無効なBMPファイルの原因文字列(biWidth異常) */
static const char* const invalid_bmp_file_reason_channel_count = "unsupported biBitCount";      /**< 無効なBMPファイルの原因文字列(biBitCount異常) */
static const char* const invalid_bmp_file_reason_undefined = "undefined";                       /**< 無効なBMPファイルの原因文字列(不明な異常) */

// ============================================================
// Private Function Declarations
// ============================================================
// Loading helpers
static loader_result_t header_load(const char* fullpath_, file_header_t* out_file_header_, info_header_t* out_info_header_);
static loader_result_t pixel_load(const char* fullpath_, const bmp_pixel_layout_t* bmp_pixel_layout_, uint8_t** out_pixels_);

// Parsing helpers
static loader_result_t file_header_parse(const char header_[54], file_header_t* out_file_header_);
static loader_result_t info_header_parse(const char header_[54], info_header_t* out_info_header_);

// Pixel normalization helpers
static loader_result_t pixel_normalize(const bmp_pixel_layout_t* bmp_pixel_layout_, const uint8_t* pixels_, uint8_t** out_pixels_, uint8_t* out_channel_count_);
static loader_result_t pixel_bgr_to_rgb(const bmp_pixel_layout_t* bmp_pixel_layout_, uint8_t* pixels_, uint8_t* out_channel_count_);
static loader_result_t pixel_flip(const bmp_pixel_layout_t* bmp_pixel_layout_, uint8_t* pixels_);
static loader_result_t padding_remove(const bmp_pixel_layout_t* bmp_pixel_layout_, const uint8_t* src_pixels_, uint8_t** out_pixels_);

// Utilities
static loader_result_t pixel_layout_initialize_from_header(const file_header_t* file_header_, const info_header_t* info_header_, bmp_pixel_layout_t* out_bmp_layout_);
static void file_header_copy(const file_header_t* src_, file_header_t* dst_);
static void info_header_copy(const info_header_t* src_, info_header_t* dst_);

// Validators
static bmp_invalid_reason_t header_is_valid(const file_header_t* file_header_, const info_header_t* info_header_);
static const char* invalid_reason_to_str(bmp_invalid_reason_t reason_);

// ============================================================
// Public API
// ============================================================
loader_result_t bmp_loader_load(const char* fullpath_, texture_pixel_layout_t* out_pixel_layout_, uint8_t** out_pixels_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    uint8_t* tmp_pixels = NULL;
    uint8_t* pixel_normalized = NULL;

    bmp_invalid_reason_t reason = BMP_FILE_UNDEFINED;

    texture_pixel_layout_t tmp_pixel_layout = { 0 };
    file_header_t tmp_file_header = { 0 };
    info_header_t tmp_info_header = { 0 };
    bmp_pixel_layout_t bmp_pixel_layout = { 0 };
    uint8_t tmp_channel_count = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(fullpath_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_pixel_layout_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_pixels_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_pixels_, ret, LOADER_BAD_OPERATION);
    if('\0' == fullpath_[0]) {
        ret = LOADER_INVALID_ARGUMENT;
        ERROR_MESSAGE("bmp_loader_load(%s) - Provided fullpath_ is not valid.", loader_result_to_str(ret));
        goto cleanup;
    }

    // Prepare.
    // ヘッダロード
    ret = header_load(fullpath_, &tmp_file_header, &tmp_info_header);
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("bmp_loader_load(%s) - Failed to load BMP header.", loader_result_to_str(ret));
        goto cleanup;
    }
    reason = header_is_valid(&tmp_file_header, &tmp_info_header);
    if(BMP_FILE_VALID != reason) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("bmp_loader_load(%s) - Invalid file header. reason = %s", loader_result_to_str(ret), invalid_reason_to_str(reason));
        goto cleanup;
    }
    //////////////////////////////////////////////////////////////////////////////////////////
    // header_is_validが成功したため、BMPのヘッダフォーマットが正しいことが確定(ピクセルデータ部は未確定)
    //////////////////////////////////////////////////////////////////////////////////////////

    // ヘッダからpixel_layoutを計算
    ret = pixel_layout_initialize_from_header(&tmp_file_header, &tmp_info_header, &bmp_pixel_layout);
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("bmp_loader_load(%s) - pixel_layout_initialize_from_header failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    // pixelロード
    ret = pixel_load(fullpath_, &bmp_pixel_layout, &tmp_pixels);   // 内部でtmp_pixelsのメモリが確保されるが、失敗時には解放される
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("bmp_loader_load(%s) - Failed to load BMP pixel data.", loader_result_to_str(ret));
        goto cleanup;
    }

    // pixel normalize
    // GLCE内部フォーマットへ変換
    ret = pixel_normalize(&bmp_pixel_layout, tmp_pixels, &pixel_normalized, &tmp_channel_count);
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("bmp_loader_load(%s) - pixel_normalize failed.", loader_result_to_str(ret));
        goto cleanup;
    }
    //////////////////////////////////////////////////////////////////////////////////////////
    // pixel_normalizeが成功したため、以降はGLCE内部で利用可能なbmpであることが確定
    //////////////////////////////////////////////////////////////////////////////////////////

    tmp_pixel_layout.channel_count = tmp_channel_count;
    tmp_pixel_layout.width = bmp_pixel_layout.width;
    tmp_pixel_layout.height = bmp_pixel_layout.height;

    // Result Validation.
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_pixel_layout_is_valid(tmp_pixel_layout)) {
        ret = LOADER_DATA_CORRUPTED;
        ERROR_MESSAGE("bmp_loader_load(%s) - Result validation failed for 'tmp_pixel_layout'.", loader_result_to_str(ret));
        goto cleanup;
    }
#endif

    // Commit.
    *out_pixel_layout_ = tmp_pixel_layout;
    *out_pixels_ = pixel_normalized;
    pixel_normalized = NULL;

    ret = LOADER_SUCCESS;

cleanup:
    if(LOADER_DATA_CORRUPTED != ret) {
        if(NULL != pixel_normalized) {
            general_allocator_free((void**)&pixel_normalized, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
        if(NULL != tmp_pixels) {
            general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
    }

    return ret;
}

void bmp_loader_pixels_destroy(uint8_t** pixels_) {
    if(NULL == pixels_ || NULL == *pixels_) {
        return;
    }
    general_allocator_free((void**)pixels_, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
}

// ============================================================
// Loading helpers
// ============================================================
/**
 * @brief BMPファイルのFile HeaderとInformation Headerを読み込む。
 *
 * @param[in] fullpath_ BMPファイルのパス
 * @param[out] out_file_header_ File Headerの格納先
 * @param[out] out_info_header_ Information Headerの格納先
 *
 * @pre fullpath_は有効なファイルパス文字列であること。
 * @pre 各出力先は書き込み可能であること。
 *
 * @post 成功時、解析したHeaderを出力する。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval LOADER_SUCCESS Header読み込み成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 * @retval LOADER_BAD_OPERATION 下位Moduleの操作条件不成立
 * @retval LOADER_NO_MEMORY メモリ確保失敗
 * @retval LOADER_LIMIT_EXCEEDED リソース上限超過
 * @retval LOADER_OVERFLOW 算術Overflow
 * @retval LOADER_FILE_OPEN_ERROR ファイルOpen失敗
 * @retval LOADER_UNSUPPORTED_FILE Headerの読み込みサイズ不正
 * @retval LOADER_RUNTIME_ERROR ファイル操作時のエラー
 * @retval LOADER_DATA_CORRUPTED 下位Moduleの整合性異常
 * @retval LOADER_UNDEFINED_ERROR 未定義のエラー
 */
static loader_result_t header_load(const char* fullpath_, file_header_t* out_file_header_, info_header_t* out_info_header_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    fs_stream_result_t ret_fs_stream = FS_STREAM_INVALID_ARGUMENT;

    fs_stream_t* fs_stream = NULL;
    size_t read_size = 0;
    char header_buf[54] = { 0 };

    file_header_t tmp_file_header = { 0 };
    info_header_t tmp_info_header = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(fullpath_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_file_header_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_info_header_, ret, LOADER_INVALID_ARGUMENT);

    // Prepare.
    ret_fs_stream = fs_stream_create(&fs_stream, fullpath_, FS_OPEN_MODE_READ_BINARY);
    if(FS_STREAM_SUCCESS != ret_fs_stream) {
        ret = loader_result_convert_fs_stream(ret_fs_stream);
        ERROR_MESSAGE("header_load(%s) - fs_stream_create failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    // ヘッダ読み込み
    ret_fs_stream = fs_stream_byte_read(fs_stream, 54, &read_size, header_buf);
    if(FS_STREAM_SUCCESS != ret_fs_stream) {
        ret = loader_result_convert_fs_stream(ret_fs_stream);
        ERROR_MESSAGE("header_load(%s) - Failed to read BMP file header.", loader_result_to_str(ret));
        goto cleanup;
    } else if(54 != read_size) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("header_load(%s) - Invalid BMP file format: header size is invalid. header size = %zu", loader_result_to_str(ret), read_size);
        goto cleanup;
    }

    // ヘッダparse
    ret = file_header_parse(header_buf, &tmp_file_header);
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("header_load(%s) - Failed to parse BMP file header.", loader_result_to_str(ret));
        goto cleanup;
    }
    ret = info_header_parse(header_buf, &tmp_info_header);
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("header_load(%s) - Failed to parse BMP info header.", loader_result_to_str(ret));
        goto cleanup;
    }

    // close失敗はfs_stream_destroy内のERROR_MESSAGEを出力するのみとし、エラー処理は行わない
    fs_stream_destroy(&fs_stream, NULL);

    // Output.
    file_header_copy(&tmp_file_header, out_file_header_);
    info_header_copy(&tmp_info_header, out_info_header_);

    ret = LOADER_SUCCESS;

cleanup:
    if(LOADER_SUCCESS != ret && LOADER_DATA_CORRUPTED != ret) {
        fs_stream_destroy(&fs_stream, NULL);
    }
    return ret;
}

/**
 * @brief BMPファイルからPaddingを含むPixel Dataを読み込む。
 *
 * @param[in] fullpath_ BMPファイルのパス
 * @param[in] bmp_pixel_layout_ BMP Pixel Layout
 * @param[out] out_pixels_ Pixel Dataの格納先
 *
 * @pre bmp_pixel_layout_は対象ファイルに対応する有効なLayoutであること。
 * @pre out_pixels_は非NULLであり、*out_pixels_はNULLであること。
 *
 * @post 成功時、Pixel Dataの所有権をcallerへ移譲する。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval LOADER_SUCCESS Pixel Data読み込み成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 * @retval LOADER_BAD_OPERATION 出力先の初期状態不正、または下位Moduleの操作条件不成立
 * @retval LOADER_NO_MEMORY メモリ確保失敗
 * @retval LOADER_LIMIT_EXCEEDED リソース上限超過
 * @retval LOADER_OVERFLOW 算術Overflow
 * @retval LOADER_FILE_OPEN_ERROR ファイルOpen失敗
 * @retval LOADER_UNSUPPORTED_FILE ファイルの読み込みサイズ不正
 * @retval LOADER_RUNTIME_ERROR ファイル操作時のエラー
 * @retval LOADER_DATA_CORRUPTED 下位Moduleの整合性異常
 * @retval LOADER_UNDEFINED_ERROR 未定義のエラー
 */
static loader_result_t pixel_load(const char* fullpath_, const bmp_pixel_layout_t* bmp_pixel_layout_, uint8_t** out_pixels_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;
    fs_stream_result_t ret_fs_stream = FS_STREAM_INVALID_ARGUMENT;

    fs_stream_t* fs_stream = NULL;
    uint8_t* tmp_buffer = NULL;
    uint8_t* tmp_pixels = NULL;
    size_t read_size_all = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(fullpath_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(bmp_pixel_layout_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_pixels_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_pixels_, ret, LOADER_BAD_OPERATION);
    // fullpath_, pixel_layout_は上位関数でvalidation済みであること

    ret_general_allocator = general_allocator_allocate(bmp_pixel_layout_->file_size, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_buffer);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = loader_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("pixel_load(%s) - general_allocator_allocate failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    ret_fs_stream = fs_stream_create(&fs_stream, fullpath_, FS_OPEN_MODE_READ_BINARY);
    if(FS_STREAM_SUCCESS != ret_fs_stream) {
        ret = loader_result_convert_fs_stream(ret_fs_stream);
        ERROR_MESSAGE("pixel_load(%s) - fs_stream_create failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    ret_fs_stream = fs_stream_byte_read(fs_stream, bmp_pixel_layout_->file_size, &read_size_all, (char*)tmp_buffer);
    if(FS_STREAM_SUCCESS != ret_fs_stream) {
        ret = loader_result_convert_fs_stream(ret_fs_stream);
        ERROR_MESSAGE("pixel_load(%s) - Failed to read BMP file(%s).", loader_result_to_str(ret), fullpath_);
        goto cleanup;
    } else if(bmp_pixel_layout_->file_size != read_size_all) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("pixel_load(%s) - Invalid file size.", loader_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(bmp_pixel_layout_->pixel_size, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_pixels);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = loader_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("pixel_load(%s) - general_allocator_allocate failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    for(size_t i = 0; i != bmp_pixel_layout_->pixel_size; ++i) {
        tmp_pixels[i] = tmp_buffer[i + bmp_pixel_layout_->pixel_offset];
    }

    // close失敗はfs_stream_destroyないのERROR_MESSAGEを出力するのみとし、エラー処理は行わない
    fs_stream_destroy(&fs_stream, NULL);
    general_allocator_free((void**)&tmp_buffer, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);

    *out_pixels_ = tmp_pixels;
    tmp_pixels = NULL;

    ret = LOADER_SUCCESS;

cleanup:
    if(LOADER_DATA_CORRUPTED != ret) {
        if(NULL != tmp_buffer) {
            general_allocator_free((void**)&tmp_buffer, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
        if(NULL != fs_stream) {
            fs_stream_destroy(&fs_stream, NULL);
        }
        if(NULL != tmp_pixels) {
            general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
    }
    return ret;
}

// ============================================================
// Parsing helpers
// ============================================================
/**
 * @brief Header DataからBMP File Headerを解析する。
 *
 * @param[in] header_ BMP Header Data
 * @param[out] out_file_header_ File Headerの格納先
 *
 * @pre header_は54 Byte以上の読み取り可能な領域を指すこと。
 * @pre out_file_header_は書き込み可能であること。
 *
 * @post 成功時、解析したFile Headerを出力する。
 *
 * @retval LOADER_SUCCESS 解析成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 */
static loader_result_t file_header_parse(const char header_[54], file_header_t* out_file_header_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    file_header_t tmp_header = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(header_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_file_header_, ret, LOADER_INVALID_ARGUMENT);

    // Prepare.
    tmp_header.bf_type = buffer_utils_le_uint16_t_get(header_);
    tmp_header.bf_size = buffer_utils_le_uint32_t_get(header_ + 2);
    tmp_header.bf_reserved1 = buffer_utils_le_uint16_t_get(header_ + 6);
    tmp_header.bf_reserved2 = buffer_utils_le_uint16_t_get(header_ + 8);
    tmp_header.bf_off_bits = buffer_utils_le_uint32_t_get(header_ + 10);

    // Output.
    file_header_copy(&tmp_header, out_file_header_);

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief Header DataからBMP Information Headerを解析する。
 *
 * @param[in] header_ BMP Header Data
 * @param[out] out_info_header_ Information Headerの格納先
 *
 * @pre header_は54 Byte以上の読み取り可能な領域を指すこと。
 * @pre out_info_header_は書き込み可能であること。
 *
 * @post 成功時、解析したInformation Headerを出力する。
 *
 * @retval LOADER_SUCCESS 解析成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 */
static loader_result_t info_header_parse(const char header_[54], info_header_t* out_info_header_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    info_header_t tmp_header = { 0 };

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(header_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_info_header_, ret, LOADER_INVALID_ARGUMENT);

    // Prepare.
    tmp_header.bi_size = buffer_utils_le_uint32_t_get(header_ + 14);
    tmp_header.bi_width = buffer_utils_le_int32_t_get(header_ + 18);
    tmp_header.bi_height = buffer_utils_le_int32_t_get(header_ + 22);
    tmp_header.bi_planes = buffer_utils_le_uint16_t_get(header_ + 26);
    tmp_header.bi_bit_count = buffer_utils_le_uint16_t_get(header_ + 28);
    tmp_header.bi_compression = buffer_utils_le_uint32_t_get(header_ + 30);
    tmp_header.bi_size_image = buffer_utils_le_uint32_t_get(header_ + 34);
    tmp_header.bi_x_pels_per_meter = buffer_utils_le_int32_t_get(header_ + 38);
    tmp_header.bi_y_pels_per_meter = buffer_utils_le_int32_t_get(header_ + 42);
    tmp_header.bi_clr_used = buffer_utils_le_uint32_t_get(header_ + 46);
    tmp_header.bi_clr_important = buffer_utils_le_uint32_t_get(header_ + 50);

    // Output.
    info_header_copy(&tmp_header, out_info_header_);

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}

// ============================================================
// Pixel normalization helpers
// ============================================================
/**
 * @brief BMP Pixel DataをGLCE内部形式へ変換する。
 *
 * @param[in] bmp_pixel_layout_ BMP Pixel Layout
 * @param[in] pixels_ 変換元のPixel Data
 * @param[out] out_pixels_ 変換後のPixel Dataの格納先
 * @param[out] out_channel_count_ Channel数の格納先
 *
 * @pre bmp_pixel_layout_は有効なLayoutであること。
 * @pre pixels_はLayoutに対応するPixel Dataを指すこと。
 * @pre out_pixels_は非NULLであり、*out_pixels_はNULLであること。
 * @pre out_channel_count_は書き込み可能であること。
 *
 * @post 成功時、PaddingのないRGBまたはRGBA Pixel Dataを出力する。
 * @post 成功時、Pixel Dataの所有権をcallerへ移譲する。
 * @post 変換元のPixel Dataは変更されない。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval LOADER_SUCCESS Pixel Data変換成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 * @retval LOADER_BAD_OPERATION 出力先の初期状態不正、またはAllocatorの操作条件不成立
 * @retval LOADER_NO_MEMORY メモリ確保失敗
 * @retval LOADER_LIMIT_EXCEEDED メモリ確保制限超過
 * @retval LOADER_OVERFLOW 算術Overflow
 * @retval LOADER_UNSUPPORTED_FILE 非対応のBit Count
 * @retval LOADER_DATA_CORRUPTED Allocatorの整合性異常
 * @retval LOADER_UNDEFINED_ERROR 未定義のエラー
 */
static loader_result_t pixel_normalize(const bmp_pixel_layout_t* bmp_pixel_layout_, const uint8_t* pixels_, uint8_t** out_pixels_, uint8_t* out_channel_count_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    uint8_t* new_pixels = NULL;
    uint8_t tmp_channel_count = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(bmp_pixel_layout_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(pixels_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_pixels_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_pixels_, ret, LOADER_BAD_OPERATION);
    IF_ARG_NULL_GOTO_CLEANUP(out_channel_count_, ret, LOADER_INVALID_ARGUMENT);

    // Prepare.
    ret = padding_remove(bmp_pixel_layout_, pixels_, &new_pixels); // 内部でnew_pixelsのメモリが確保されるが、失敗時には解放される
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("bmp_loader_load(%s) - Failed to remove BMP row padding.", loader_result_to_str(ret));
        goto cleanup;
    }

    ret = pixel_bgr_to_rgb(bmp_pixel_layout_, new_pixels, &tmp_channel_count);
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("bmp_loader_load(%s) - Failed to convert BGR to RGB.", loader_result_to_str(ret));
        goto cleanup;
    }

    if(bmp_pixel_layout_->requires_vertical_flip) {
        ret = pixel_flip(bmp_pixel_layout_, new_pixels);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("bmp_loader_load(%s) - Failed to flip BMP pixel data vertically.", loader_result_to_str(ret));
            goto cleanup;
        }
    }

    // Output.
    *out_pixels_ = new_pixels;
    *out_channel_count_ = tmp_channel_count;
    new_pixels = NULL;

    ret = LOADER_SUCCESS;

cleanup:
    if(LOADER_DATA_CORRUPTED != ret) {
        if(NULL != new_pixels) {
            general_allocator_free((void**)&new_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
    }
    return ret;
}

/**
 * @brief Pixel DataのChannel OrderをBGR(A)からRGB(A)へ変換する。
 *
 * @param[in] bmp_pixel_layout_ BMP Pixel Layout
 * @param[in,out] pixels_ 変換対象のPixel Data
 * @param[out] out_channel_count_ Channel数の格納先
 *
 * @pre bmp_pixel_layout_は有効なLayoutであること。
 * @pre pixels_はPadding除去済みの書き込み可能なPixel Dataを指すこと。
 * @pre out_channel_count_は書き込み可能であること。
 *
 * @post 成功時、Red ChannelとBlue Channelが入れ替わる。
 * @post 成功時、Channel数として3または4を出力する。
 *
 * @retval LOADER_SUCCESS Channel Order変換成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 * @retval LOADER_UNSUPPORTED_FILE 非対応のBit Count
 */
static loader_result_t pixel_bgr_to_rgb(const bmp_pixel_layout_t* bmp_pixel_layout_, uint8_t* pixels_, uint8_t* out_channel_count_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    size_t ii = 0;
    int32_t channel_count = 0;
    int32_t bit_count = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(bmp_pixel_layout_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(pixels_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_channel_count_, ret, LOADER_INVALID_ARGUMENT);
    if(24 != bmp_pixel_layout_->bit_count && 32 != bmp_pixel_layout_->bit_count) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("pixel_bgr_to_rgb(%s) - Provided pixel_layout_->bit_count is not valid.", loader_result_to_str(ret));
        goto cleanup;
    }
    bit_count = bmp_pixel_layout_->bit_count;
    channel_count = bit_count / 8;

    // Commit.
    for(int32_t i = 0; i != bmp_pixel_layout_->height; ++i) {
        for(int32_t j = 0; j != bmp_pixel_layout_->width; ++j) {
            const uint8_t tmp = pixels_[ii];
            pixels_[ii] = pixels_[ii + 2];
            pixels_[ii + 2] = tmp;
            ii += (size_t)channel_count;
        }
    }
    *out_channel_count_ = (uint8_t)channel_count;

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief Pixel Dataを垂直方向に反転する。
 *
 * @param[in] bmp_pixel_layout_ BMP Pixel Layout
 * @param[in,out] pixels_ 反転対象のPixel Data
 *
 * @pre bmp_pixel_layout_は有効なLayoutであること。
 * @pre pixels_はPadding除去済みの書き込み可能なPixel Dataを指すこと。
 *
 * @post 成功時、Pixel Dataの行順序が反転する。
 *
 * @retval LOADER_SUCCESS 反転成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 */
static loader_result_t pixel_flip(const bmp_pixel_layout_t* bmp_pixel_layout_, uint8_t* pixels_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(bmp_pixel_layout_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(pixels_, ret, LOADER_INVALID_ARGUMENT);

    // Commit.
    if(1 == bmp_pixel_layout_->height) {
        // flip不要なので何もしない
    } else if(2 == bmp_pixel_layout_->height) {
        for(size_t i = 0; i != bmp_pixel_layout_->raw_data_size; ++i) {
            uint8_t tmp = pixels_[i];
            pixels_[i] = pixels_[bmp_pixel_layout_->raw_data_size + i];
            pixels_[bmp_pixel_layout_->raw_data_size + i] = tmp;
        }
    } else {
        size_t back = (size_t)(bmp_pixel_layout_->height) - 1;
        const size_t to = (size_t)(bmp_pixel_layout_->height) / 2;
        for(size_t i = 0; i != to; ++i) {
            for(size_t j = 0; j != bmp_pixel_layout_->raw_data_size; ++j) {
                uint8_t tmp = pixels_[i * bmp_pixel_layout_->raw_data_size + j];
                pixels_[i * bmp_pixel_layout_->raw_data_size + j] = pixels_[back * bmp_pixel_layout_->raw_data_size + j];
                pixels_[back * bmp_pixel_layout_->raw_data_size + j] = tmp;
            }
            back = back - 1;
        }
    }

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief BMP Pixel DataからRow Paddingを除去したPixel Dataを生成する。
 *
 * @param[in] bmp_pixel_layout_ BMP Pixel Layout
 * @param[in] src_pixels_ Paddingを含むPixel Data
 * @param[out] out_pixels_ Padding除去後のPixel Dataの格納先
 *
 * @pre bmp_pixel_layout_は有効なLayoutであること。
 * @pre src_pixels_はLayoutに対応するPixel Dataを指すこと。
 * @pre out_pixels_は非NULLであり、*out_pixels_はNULLであること。
 *
 * @post 成功時、Pixel Dataの所有権をcallerへ移譲する。
 * @post 変換元のPixel Dataは変更されない。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval LOADER_SUCCESS Padding除去成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 * @retval LOADER_BAD_OPERATION 出力先の初期状態不正、またはAllocatorの操作条件不成立
 * @retval LOADER_NO_MEMORY メモリ確保失敗
 * @retval LOADER_LIMIT_EXCEEDED メモリ確保制限超過
 * @retval LOADER_OVERFLOW 算術Overflow
 * @retval LOADER_DATA_CORRUPTED Allocatorの整合性異常
 * @retval LOADER_UNDEFINED_ERROR 未定義のエラー
 */
static loader_result_t padding_remove(const bmp_pixel_layout_t* bmp_pixel_layout_, const uint8_t* src_pixels_, uint8_t** out_pixels_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    uint8_t* new_pixels = NULL;
    uintptr_t src_addr = 0;
    uintptr_t dst_addr = 0;
    size_t new_pixel_size = 0;
    size_t height = 0;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(bmp_pixel_layout_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(src_pixels_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_pixels_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_pixels_, ret, LOADER_BAD_OPERATION);

    // Prepare.
    height = (size_t)bmp_pixel_layout_->height;
    new_pixel_size = bmp_pixel_layout_->raw_data_size * height;    // 既にpixel_layout_の初期化でstride x heightの計算に成功しているため、オーバーフローチェックは不要(stride >= raw_data_size)
    ret_general_allocator = general_allocator_allocate(new_pixel_size, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&new_pixels);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = loader_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("bmp_loader_padding_remove(%s) - general_allocator_allocate failed.", loader_result_to_str(ret));
        goto cleanup;
    }
    for(size_t i = 0; i != height; ++i) {
        src_addr = (uintptr_t)(src_pixels_) + (i * bmp_pixel_layout_->stride);
        dst_addr = (uintptr_t)(new_pixels) + (i * bmp_pixel_layout_->raw_data_size);
        memcpy((void*)dst_addr, (void*)src_addr, bmp_pixel_layout_->raw_data_size);
    }

    // Output.
    *out_pixels_ = new_pixels;
    new_pixels = NULL;

    ret = LOADER_SUCCESS;

cleanup:
    if(LOADER_DATA_CORRUPTED != ret) {
        if(NULL != new_pixels) {
            general_allocator_free((void**)&new_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
    }

    return ret;
}

// ============================================================
// Utilities
// ============================================================
/**
 * @brief BMP HeaderからPixel DataのLayoutを算出する。
 *
 * @param[in] file_header_ File Header
 * @param[in] info_header_ Information Header
 * @param[out] out_bmp_layout_ BMP Pixel Layoutの格納先
 *
 * @pre 両Headerはheader_is_valid()による検証に成功していること。
 * @pre out_bmp_layout_は書き込み可能であること。
 *
 * @post 成功時、有効なBMP Pixel Layoutを出力する。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval LOADER_SUCCESS Layout算出成功
 * @retval LOADER_INVALID_ARGUMENT 引数不正
 * @retval LOADER_OVERFLOW 算術Overflow
 * @retval LOADER_UNSUPPORTED_FILE Pixel Dataのサイズ不整合
 */
static loader_result_t pixel_layout_initialize_from_header(const file_header_t* file_header_, const info_header_t* info_header_, bmp_pixel_layout_t* out_bmp_layout_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    size_t width = 0;
    size_t height = 0;
    size_t bits_per_pixel = 0;
    size_t stride = 0;              // Paddingを含む1行あたりのByte数
    size_t pixel_buffer_size = 0;   // 全行の合計Byte数
    size_t raw_data_size = 0;       // Paddingを含まない1行あたりのByte数
    size_t bits_per_row = 0;        // Paddingを含まない1行あたりのBit数
    bool flip_require = false;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(file_header_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(info_header_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_bmp_layout_, ret, LOADER_INVALID_ARGUMENT);

    // Prepare.
    width = (size_t)(info_header_->bi_width);
    flip_require = (0 < info_header_->bi_height) ? true : false;
    height = flip_require ? (size_t)(info_header_->bi_height) : (size_t)(-(int64_t)info_header_->bi_height);
    bits_per_pixel = (size_t)(info_header_->bi_bit_count);

    // 1行あたりのPixel DataのBit数
    if(!size_mul_checked(width, bits_per_pixel, &bits_per_row)) {
        ret = LOADER_OVERFLOW;
        ERROR_MESSAGE("pixel_layout_initialize_from_header(%s) - row bit count overflow.", loader_result_to_str(ret));
        goto cleanup;
    }
    // Bit数をByte数へ変換(端数は切り上げ)
    raw_data_size = size_howmany(bits_per_row, 8);

    // BMPの各行は4 bytes境界にアラインされる。
    // raw_data_size + 4 - 1がoverflowすることはないためチェック不要
    stride = size_roundup2(raw_data_size, 4);

    // Paddingを含むPixel Buffer全体のサイズ
    if(!size_mul_checked(stride, height, &pixel_buffer_size)) {
        ret = LOADER_OVERFLOW;
        ERROR_MESSAGE("pixel_layout_initialize_from_header(%s) - pixel buffer size overflow.", loader_result_to_str(ret));
        goto cleanup;
    }

    if(pixel_buffer_size > ((size_t)file_header_->bf_size - (size_t)file_header_->bf_off_bits)) {
        ret = LOADER_UNSUPPORTED_FILE;
        goto cleanup;
    }

    // Output.
    out_bmp_layout_->bit_count = info_header_->bi_bit_count;
    out_bmp_layout_->file_size = file_header_->bf_size;
    out_bmp_layout_->height = (int32_t)height;
    out_bmp_layout_->raw_data_size = raw_data_size;
    out_bmp_layout_->pixel_offset = file_header_->bf_off_bits;
    out_bmp_layout_->pixel_size = pixel_buffer_size;
    out_bmp_layout_->requires_vertical_flip = flip_require;
    out_bmp_layout_->stride = stride;
    out_bmp_layout_->width = (int32_t)width;

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief File Headerをコピーする。
 *
 * @param[in] src_ コピー元のFile Header
 * @param[out] dst_ コピー先のFile Header
 *
 * @pre src_とdst_はアクセス可能なHeaderを指すこと。
 */
static void file_header_copy(const file_header_t* src_, file_header_t* dst_) {
    if(NULL == src_ || NULL == dst_) {
        return;
    }
    dst_->bf_off_bits = src_->bf_off_bits;
    dst_->bf_reserved1 = src_->bf_reserved1;
    dst_->bf_reserved2 = src_->bf_reserved2;
    dst_->bf_size = src_->bf_size;
    dst_->bf_type = src_->bf_type;
}

/**
 * @brief Information Headerをコピーする。
 *
 * @param[in] src_ コピー元のInformation Header
 * @param[out] dst_ コピー先のInformation Header
 *
 * @pre src_とdst_はアクセス可能なHeaderを指すこと。
 */
static void info_header_copy(const info_header_t* src_, info_header_t* dst_) {
    if(NULL == src_ || NULL == dst_) {
        return;
    }
    dst_->bi_bit_count = src_->bi_bit_count;
    dst_->bi_clr_important = src_->bi_clr_important;
    dst_->bi_clr_used = src_->bi_clr_used;
    dst_->bi_compression = src_->bi_compression;
    dst_->bi_height = src_->bi_height;
    dst_->bi_planes = src_->bi_planes;
    dst_->bi_size = src_->bi_size;
    dst_->bi_size_image = src_->bi_size_image;
    dst_->bi_width = src_->bi_width;
    dst_->bi_x_pels_per_meter = src_->bi_x_pels_per_meter;
    dst_->bi_y_pels_per_meter = src_->bi_y_pels_per_meter;
}

// ============================================================
// Validators
// ============================================================
/**
 * @brief BMP Headerの検証結果を文字列へ変換する。
 *
 * @param[in] reason_ Headerの検証結果
 *
 * @return 検証結果に対応する静的文字列
 */
static const char* invalid_reason_to_str(bmp_invalid_reason_t reason_) {
    switch(reason_) {
    case BMP_FILE_VALID:
        return invalid_bmp_file_reason_valid;
    case BMP_FILE_INVALID_BF_TYPE:
        return invalid_bmp_file_reason_bf_type;
    case BMP_FILE_INVALID_BF_RESERVED:
        return invalid_bmp_file_reason_bf_reserved;
    case BMP_FILE_INVALID_BF_SIZE:
        return invalid_bmp_file_reason_bf_size;
    case BMP_FILE_INVALID_BF_OFF_BITS:
        return invalid_bmp_file_reason_bf_off_bits;
    case BMP_FILE_INVALID_BI_SIZE:
        return invalid_bmp_file_reason_bi_size;
    case BMP_FILE_INVALID_BI_PLANES:
        return invalid_bmp_file_reason_bi_planes;
    case BMP_FILE_INVALID_COMPRESSION:
        return invalid_bmp_file_reason_compression;
    case BMP_FILE_INVALID_HEIGHT:
        return invalid_bmp_file_reason_height;
    case BMP_FILE_INVALID_WIDTH:
        return invalid_bmp_file_reason_width;
    case BMP_FILE_INVALID_CHANNEL_COUNT:
        return invalid_bmp_file_reason_channel_count;
    case BMP_FILE_UNDEFINED:
        return invalid_bmp_file_reason_undefined;
    default:
        return invalid_bmp_file_reason_undefined;
    }
}

/**
 * @brief BMP HeaderがLoaderのHeader受入条件を満たすか検証する。
 *
 * @param[in] file_header_ 検証対象のFile Header
 * @param[in] info_header_ 検証対象のInformation Header
 *
 * @return Headerの検証結果
 */
static bmp_invalid_reason_t header_is_valid(const file_header_t* file_header_, const info_header_t* info_header_) {
    if(NULL == file_header_ || NULL == info_header_) {
        DEBUG_MESSAGE("BMP header validation failed: file_header or info_header is NULL. file_header=%p, info_header=%p", (const void*)file_header_, (const void*)info_header_);
        return BMP_FILE_UNDEFINED;
    }

    if(0x4D42 != file_header_->bf_type) {
        DEBUG_MESSAGE("is_bmp_supported - Invalid BMP signature: expected=0x4D42('BM'), actual=0x%04X", file_header_->bf_type);
        return BMP_FILE_INVALID_BF_TYPE;
    } else if(0 != file_header_->bf_reserved1 || 0 != file_header_->bf_reserved2) {
        DEBUG_MESSAGE("is_bmp_supported - Invalid BMP reserved fields: expected bfReserved1=0 and bfReserved2=0, actual bfReserved1=%u, bfReserved2=%u", file_header_->bf_reserved1, file_header_->bf_reserved2);
        return BMP_FILE_INVALID_BF_RESERVED;
    } else if(54 >= file_header_->bf_size) {
        DEBUG_MESSAGE("is_bmp_supported - Invalid BMP file size: bfSize must be greater than BMP header size. bfSize=%u", file_header_->bf_size);
        return BMP_FILE_INVALID_BF_SIZE;
    } else if(54 > file_header_->bf_off_bits) {
        DEBUG_MESSAGE("is_bmp_supported - Invalid BMP pixel data offset: bfOffBits must be at least 54 for BITMAPINFOHEADER. bfOffBits=%u, minimum=54", file_header_->bf_off_bits);
        return BMP_FILE_INVALID_BF_OFF_BITS;
    } else if(file_header_->bf_size <= file_header_->bf_off_bits) {
        DEBUG_MESSAGE("is_bmp_supported - Invalid BMP pixel data offset: bfOffBits must be smaller than bfSize. bfOffBits=%u, bfSize=%u", file_header_->bf_off_bits, file_header_->bf_size);
        return BMP_FILE_INVALID_BF_OFF_BITS;
    } else if(40 != info_header_->bi_size) {
        DEBUG_MESSAGE("is_bmp_supported - Unsupported DIB header size: only BITMAPINFOHEADER(40 bytes) is supported. biSize=%u", info_header_->bi_size);
        return BMP_FILE_INVALID_BI_SIZE;
    } else if(1 != info_header_->bi_planes) {
        DEBUG_MESSAGE("is_bmp_supported - Invalid BMP plane count: biPlanes must be 1. biPlanes=%u", info_header_->bi_planes);
        return BMP_FILE_INVALID_BI_PLANES;
    } else if(0 != info_header_->bi_compression) {
        DEBUG_MESSAGE("is_bmp_supported - Unsupported BMP compression: only BI_RGB(0) is supported. biCompression=%u", info_header_->bi_compression);
        return BMP_FILE_INVALID_COMPRESSION;
    } else if(0 == info_header_->bi_height || INT32_MIN == info_header_->bi_height) {
        DEBUG_MESSAGE("is_bmp_supported - Unsupported BMP height");
        return BMP_FILE_INVALID_HEIGHT;
    } else if(0 == info_header_->bi_width || info_header_->bi_width < 0) {
        DEBUG_MESSAGE("is_bmp_supported - Unsupported BMP width");
        return BMP_FILE_INVALID_WIDTH;
    } else if(1 != info_header_->bi_bit_count && 4 != info_header_->bi_bit_count && 8 != info_header_->bi_bit_count && 16 != info_header_->bi_bit_count && 24 != info_header_->bi_bit_count && 32 != info_header_->bi_bit_count) {
        DEBUG_MESSAGE("is_bmp_supported - Unsupported BMP bit count");
        return BMP_FILE_INVALID_CHANNEL_COUNT;
    } else {
        return BMP_FILE_VALID;
    }
}
