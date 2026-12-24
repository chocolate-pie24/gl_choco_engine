// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/** @ingroup renderer
 *
 * @file gl33_texture.c
 * @author chocolate-pie24
 * @brief OpenGL3.3用のテクスチャ操作関数の実装
 *
 * @date 2026-05-15
 *
 */
#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_texture.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <GL/glew.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/core/renderer_backend_texture_types.h"
#include "engine/systems/renderer/renderer_backend/core/renderer_backend_err_utils.h"
#include "engine/systems/renderer/renderer_backend/vtables/renderer_backend_texture_vtable.h"

/**
 * @brief OpenGL Textureの内部状態を管理する構造体。
 *
 * @note 生成済みTextureではhandleは非0であり、configは有効である。
 */
struct renderer_backend_texture {
    GLuint handle;                  /**< Owned OpenGL Texture Handle */
    texture_gpu_config_t config;    /**< Texture生成時の設定 */
};

static renderer_backend_result_t gl33_texture_create(const texture_gpu_config_t* config_, renderer_backend_texture_t** out_texture_handle_);
static void gl33_texture_destroy(renderer_backend_texture_t** texture_handle_);
static renderer_backend_result_t gl33_texture_bind(const renderer_backend_texture_t* texture_handle_, int32_t texture_unit_index_);
static renderer_backend_result_t gl33_texture_unbind(const renderer_backend_texture_t* texture_handle_, int32_t texture_unit_index_);
static renderer_backend_result_t gl33_texture_pixel_upload(const renderer_backend_texture_t* texture_handle_, int32_t width_, int32_t height_, const uint8_t* pixels_);

static bool resolve_min_filter_config(texture_min_filter_config_t src_, GLint* dst_);
static bool resolve_mag_filter_config(texture_mag_filter_config_t src_, GLint* dst_);
static bool resolve_wrap_config(texture_wrap_config_t src_, GLint* dst_);

// OpenGLモック関数プロトタイプ宣言
static void mock_glGetIntegerv(GLenum pname_, GLint* data_);
static void mock_glGenTextures(GLsizei n_, GLuint* textures_);
static void mock_glActiveTexture(GLenum texture_);
static void mock_glBindTexture(GLenum target_, GLuint texture_);
static void mock_glTexParameteri(GLenum target_, GLenum pname_, GLint param_);
static void mock_glDeleteTextures(GLsizei n_, const GLuint* textures_);
static void mock_glTexImage2D(GLenum target_, GLint level_, GLint internalformat_, GLsizei width_, GLsizei height_, GLint border_, GLenum format_, GLenum type_, const void* data_);

static bool gl33_texture_is_valid(const renderer_backend_texture_t* texture_handle_);

static const renderer_texture_vtable_t s_gl33_texture_vtable = {
    .renderer_texture_create = gl33_texture_create,
    .renderer_texture_destroy = gl33_texture_destroy,
    .renderer_texture_bind = gl33_texture_bind,
    .renderer_texture_unbind = gl33_texture_unbind,
    .renderer_texture_pixel_upload = gl33_texture_pixel_upload,
    .renderer_texture_is_valid = gl33_texture_is_valid,
};  /**< OpenGL3.3用テクスチャ操作仮想関数テーブル */

const renderer_texture_vtable_t* gl33_texture_vtable_get(void) {
    // TODO: 外部からの失敗注入についてどうするか考える
    return &s_gl33_texture_vtable;
}

/**
 * @brief OpenGL Textureを生成し、FilterおよびWrapを設定する。
 *
 * @param[in] config_ Texture生成設定
 * @param[out] out_texture_handle_ Texture管理Objectの格納先
 *
 * @pre config_は有効なTexture生成設定であること。
 * @pre out_texture_handle_は非NULLであり、*out_texture_handle_はNULLであること。
 * @pre 対応するOpenGL ContextがCurrentであること。
 *
 * @post 成功時、Texture管理Objectの所有権をcallerへ移譲する。
 * @post 成功時、Texture Unit 0のGL_TEXTURE_2D Bindingは解除される。
 * @post 成功時、Active Texture Unitは呼び出し前の状態に復元される。
 * @post Pixel DataはUploadされない。
 * @post 失敗時、出力先は変更されない。
 *
 * @retval RENDERER_BACKEND_SUCCESS 生成処理成功
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT 引数または生成設定不正
 * @retval RENDERER_BACKEND_BAD_OPERATION 出力先の初期状態不正、またはAllocatorの操作条件不成立
 * @retval RENDERER_BACKEND_NO_MEMORY メモリ確保失敗
 * @retval RENDERER_BACKEND_LIMIT_EXCEEDED AllocatorのAccounting上限超過
 * @retval RENDERER_BACKEND_OVERFLOW Allocation Size算出時のOverflow
 * @retval RENDERER_BACKEND_DATA_CORRUPTED Allocatorの整合性異常
 *
 * @note OpenGL APIの実行結果は検証しない。
 */
static renderer_backend_result_t gl33_texture_create(const texture_gpu_config_t* config_, renderer_backend_texture_t** out_texture_handle_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    renderer_backend_texture_t* tmp_texture = NULL;
    GLint min_filter = GL_NEAREST;
    GLint mag_filter = GL_NEAREST;
    GLint wrap_config_s_axis = GL_REPEAT;
    GLint wrap_config_t_axis = GL_REPEAT;
    GLint current_unit = GL_TEXTURE0;

    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_handle_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_texture_handle_, ret, RENDERER_BACKEND_BAD_OPERATION);
    if(!texture_gpu_config_is_valid(config_)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_texture_create(%s) - Provided config_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(!resolve_min_filter_config(config_->min_filter_config, &min_filter) || !resolve_mag_filter_config(config_->mag_filter_config, &mag_filter)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_texture_create(%s) - Provided config_->min_filter_config or config_->mag_filter_config is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(!resolve_wrap_config(config_->wrap_config_s_axis, &wrap_config_s_axis) || !resolve_wrap_config(config_->wrap_config_t_axis, &wrap_config_t_axis)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_texture_create(%s) - Provided config_->wrap_config_s_axis or config_->wrap_config_t_axis is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(renderer_backend_texture_t), GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_texture);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = renderer_backend_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("gl33_texture_create(%s) - general_allocator_allocate failed.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    tmp_texture->handle = 0;
    tmp_texture->config = *config_;

    mock_glGetIntegerv(GL_ACTIVE_TEXTURE, &current_unit);

    mock_glGenTextures(1, &tmp_texture->handle);
    mock_glActiveTexture(GL_TEXTURE0);

    mock_glBindTexture(GL_TEXTURE_2D, tmp_texture->handle);

    mock_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min_filter);
    mock_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, mag_filter);

    mock_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap_config_s_axis);   // s軸
    mock_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap_config_t_axis);   // t軸

    mock_glBindTexture(GL_TEXTURE_2D, 0);

    mock_glActiveTexture((GLenum)current_unit);

    *out_texture_handle_ = tmp_texture;

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief OpenGL TextureおよびTexture管理Objectを破棄する。
 *
 * @param[in,out] texture_handle_ 破棄対象のTexture管理Objectの格納先
 *
 * @pre 破棄対象が存在する場合、callerはその所有権を保有していること。
 * @pre 破棄対象が存在する場合、対応するOpenGL ContextがCurrentであること。
 *
 * @post 破棄処理後、*texture_handle_はNULLになる。
 *
 * @note texture_handle_または*texture_handle_がNULLの場合は何もしない。
 * @note OpenGL APIおよびGeneral Allocatorの解放結果は検証・通知しない。
 */
static void gl33_texture_destroy(renderer_backend_texture_t** texture_handle_) {
    if(NULL == texture_handle_) {
        return;
    }
    if(NULL == *texture_handle_) {
        return;
    }
    mock_glDeleteTextures(1, &(*texture_handle_)->handle);

    general_allocator_free((void**)texture_handle_, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);

    *texture_handle_ = NULL;
}

/**
 * @brief 指定されたTexture UnitにOpenGL TextureをBindする。
 *
 * @param[in] texture_handle_ Bind対象のTexture管理Object
 * @param[in] texture_unit_index_ 0始まりのTexture Unit Index
 *
 * @pre texture_handle_は有効なTexture管理Objectであること。
 * @pre texture_unit_index_はOpenGL実装がサポートする範囲内であること。
 * @pre 対応するOpenGL ContextがCurrentであること。
 *
 * @post 成功時、指定されたTexture UnitがActiveになる。
 * @post 成功時、対象TextureのGL_TEXTURE_2DへのBindが要求される。
 *
 * @retval RENDERER_BACKEND_SUCCESS Bind処理成功
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT texture_handle_がNULL、またはTexture Unit Indexが負数
 * @retval RENDERER_BACKEND_DATA_CORRUPTED OpenGL Texture Handleが0
 *
 * @note Texture Unit Indexの上限およびOpenGL APIの実行結果は検証しない。
 */
static renderer_backend_result_t gl33_texture_bind(const renderer_backend_texture_t* texture_handle_, int32_t texture_unit_index_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(texture_handle_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(0 == texture_handle_->handle) {
        ret = RENDERER_BACKEND_DATA_CORRUPTED;
        ERROR_MESSAGE("gl33_texture_bind(%s) - Provided texture_handle_ is corrupted.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(0 > texture_unit_index_) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_texture_bind(%s) - Provided texture_unit_index_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    mock_glActiveTexture(GL_TEXTURE0 + (GLenum)texture_unit_index_);
    mock_glBindTexture(GL_TEXTURE_2D, texture_handle_->handle);

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief 指定されたTexture UnitのGL_TEXTURE_2D Bindingを解除する。
 *
 * @param[in] texture_handle_ Texture管理Object
 * @param[in] texture_unit_index_ 0始まりのTexture Unit Index
 *
 * @pre texture_handle_は有効なTexture管理Objectであること。
 * @pre texture_unit_index_はOpenGL実装がサポートする範囲内であること。
 * @pre 対応するOpenGL ContextがCurrentであること。
 *
 * @post 成功時、指定されたTexture UnitがActiveになる。
 * @post 成功時、GL_TEXTURE_2DへのTexture 0のBindが要求される。
 *
 * @retval RENDERER_BACKEND_SUCCESS Unbind処理成功
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT texture_handle_がNULL、またはTexture Unit Indexが負数
 * @retval RENDERER_BACKEND_DATA_CORRUPTED OpenGL Texture Handleが0
 *
 * @note 現在BindされているTextureとtexture_handle_の一致は検証しない。
 * @note Texture Unit Indexの上限およびOpenGL APIの実行結果は検証しない。
 */
static renderer_backend_result_t gl33_texture_unbind(const renderer_backend_texture_t* texture_handle_, int32_t texture_unit_index_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(texture_handle_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(0 == texture_handle_->handle) {
        ret = RENDERER_BACKEND_DATA_CORRUPTED;
        ERROR_MESSAGE("gl33_texture_unbind(%s) - Provided texture_handle_ is corrupted.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(0 > texture_unit_index_) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_texture_unbind(%s) - Provided texture_unit_index_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    mock_glActiveTexture(GL_TEXTURE0 + (GLenum)texture_unit_index_);
    mock_glBindTexture(GL_TEXTURE_2D, 0);

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief OpenGL TextureへPixel DataをUploadする。
 *
 * @param[in] texture_handle_ Upload対象のTexture管理Object
 * @param[in] width_ 画像の幅
 * @param[in] height_ 画像の高さ
 * @param[in] pixels_ Upload対象のPixel Data
 *
 * @pre texture_handle_は有効なTexture管理Objectであること。
 * @pre 対象TextureはActive Texture UnitにBindされていること。
 * @pre width_およびheight_は正数であること。
 * @pre pixels_は画像サイズおよびTexture Formatに対応する読み取り可能な領域を指すこと。
 * @pre GL_UNPACK_ALIGNMENTは1であること。
 * @pre 対応するOpenGL ContextがCurrentであること。
 *
 * @post 成功時、Pixel DataのUploadが要求される。
 * @post Pixel Dataの所有権は変更されない。
 *
 * @retval RENDERER_BACKEND_SUCCESS Upload処理成功
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT 引数不正
 * @retval RENDERER_BACKEND_DATA_CORRUPTED Texture Format不正
 *
 * @note TextureのBinding状態およびOpenGL APIの実行結果は検証しない。
 */
static renderer_backend_result_t gl33_texture_pixel_upload(const renderer_backend_texture_t* texture_handle_, int32_t width_, int32_t height_, const uint8_t* pixels_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(pixels_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(texture_handle_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(0 >= width_ || 0 >= height_) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_texture_pixel_upload(%s) - Provided width_ or height_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    if(TEXTURE_FORMAT_R8UI == texture_handle_->config.format) {
        mock_glTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, (GLsizei)width_, (GLsizei)height_, 0, GL_RED_INTEGER, GL_UNSIGNED_BYTE, pixels_);
    } else if(TEXTURE_FORMAT_RGB8 == texture_handle_->config.format) {
        mock_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, (GLsizei)width_, (GLsizei)height_, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels_);

    } else if(TEXTURE_FORMAT_RGBA8 == texture_handle_->config.format) {
        mock_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width_, (GLsizei)height_, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels_);
    } else {
        ret = RENDERER_BACKEND_DATA_CORRUPTED;
        ERROR_MESSAGE("gl33_texture_pixel_upload(%s) - Provided texture_handle_ is corrupted.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief Min Filter設定をOpenGL設定値へ変換する。
 *
 * @param[in] src_ 変換元のMin Filter設定
 * @param[out] dst_ OpenGL設定値の格納先
 *
 * @pre dst_は書き込み可能であること。
 *
 * @post 失敗時、出力先は変更されない。
 *
 * @retval true 変換成功
 * @retval false 非対応の設定値、またはdst_がNULL
 */
static bool resolve_min_filter_config(texture_min_filter_config_t src_, GLint* dst_) {
    bool ret = false;

    if(NULL == dst_) {
        return false;
    }

    switch(src_) {
    case TEXTURE_MIN_FILTER_CONFIG_NEAREST:
        *dst_ = GL_NEAREST;
        ret = true;
        break;
    case TEXTURE_MIN_FILTER_CONFIG_LINEAR:
        *dst_ = GL_LINEAR;
        ret = true;
        break;
    // case TEXTURE_MIN_FILTER_CONFIG_NEAREST_MIPMAP_NEAREST:
    //     *dst_ = GL_NEAREST_MIPMAP_NEAREST;
    //     ret = true;
    //     break;
    // case TEXTURE_MIN_FILTER_CONFIG_LINEAR_MIPMAP_NEAREST:
    //     *dst_ = GL_LINEAR_MIPMAP_NEAREST;
    //     ret = true;
    //     break;
    // case TEXTURE_MIN_FILTER_CONFIG_NEAREST_MIPMAP_LINEAR:
    //     *dst_ = GL_NEAREST_MIPMAP_LINEAR;
    //     ret = true;
    //     break;
    // case TEXTURE_MIN_FILTER_CONFIG_LINEAR_MIPMAP_LINEAR:
    //     *dst_ = GL_LINEAR_MIPMAP_LINEAR;
    //     ret = true;
    //     break;
    default:
        ret = false;
        break;
    }
    return ret;
}

/**
 * @brief Mag Filter設定をOpenGL設定値へ変換する。
 *
 * @param[in] src_ 変換元のMag Filter設定
 * @param[out] dst_ OpenGL設定値の格納先
 *
 * @pre dst_は書き込み可能であること。
 *
 * @post 失敗時、出力先は変更されない。
 *
 * @retval true 変換成功
 * @retval false 非対応の設定値、またはdst_がNULL
 */
static bool resolve_mag_filter_config(texture_mag_filter_config_t src_, GLint* dst_) {
    bool ret = false;

    if(NULL == dst_) {
        return false;
    }

    switch(src_) {
    case TEXTURE_MAG_FILTER_CONFIG_NEAREST:
        *dst_ = GL_NEAREST;
        ret = true;
        break;
    case TEXTURE_MAG_FILTER_CONFIG_LINEAR:
        *dst_ = GL_LINEAR;
        ret = true;
        break;
    default:
        ret = false;
        break;
    }
    return ret;
}

/**
 * @brief Wrap設定をOpenGL設定値へ変換する。
 *
 * @param[in] src_ 変換元のWrap設定
 * @param[out] dst_ OpenGL設定値の格納先
 *
 * @pre dst_は書き込み可能であること。
 *
 * @post 失敗時、出力先は変更されない。
 *
 * @retval true 変換成功
 * @retval false 非対応の設定値、またはdst_がNULL
 */
static bool resolve_wrap_config(texture_wrap_config_t src_, GLint* dst_) {
    bool ret = false;

    if(NULL == dst_) {
        return false;
    }

    switch(src_) {
    case TEXTURE_WRAP_CONFIG_REPEAT:
        *dst_ = GL_REPEAT;
        ret = true;
        break;
    case TEXTURE_WRAP_CONFIG_MIRRORED_REPEAT:
        *dst_ = GL_MIRRORED_REPEAT;
        ret = true;
        break;
    case TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE:
        *dst_ = GL_CLAMP_TO_EDGE;
        ret = true;
        break;
    case TEXTURE_WRAP_CONFIG_CLAMP_TO_BORDER:
        *dst_ = GL_CLAMP_TO_BORDER;
        ret = true;
        break;
    default:
        ret = false;
        break;
    }
    return ret;
}

static void NO_COVERAGE mock_glGetIntegerv(GLenum pname_, GLint* data_) {
    glGetIntegerv(pname_, data_);
}

static void NO_COVERAGE mock_glGenTextures(GLsizei n_, GLuint* textures_) {
    glGenTextures(n_, textures_);
}

static void NO_COVERAGE mock_glActiveTexture(GLenum texture_) {
    glActiveTexture(texture_);
}

static void NO_COVERAGE mock_glBindTexture(GLenum target_, GLuint texture_) {
    glBindTexture(target_, texture_);
}

static void NO_COVERAGE mock_glTexParameteri(GLenum target_, GLenum pname_, GLint param_) {
    glTexParameteri(target_, pname_, param_);
}

static void NO_COVERAGE mock_glDeleteTextures(GLsizei n_, const GLuint* textures_) {
    glDeleteTextures(n_, textures_);
}

static void NO_COVERAGE mock_glTexImage2D(GLenum target_, GLint level_, GLint internalformat_, GLsizei width_, GLsizei height_, GLint border_, GLenum format_, GLenum type_, const void* data_) {
    glTexImage2D(target_, level_, internalformat_, width_, height_, border_, format_, type_, data_);
}

/**
 * @brief OpenGL Texture管理Objectの整合性を検証する。
 *
 * @param[in] texture_handle_ 検証対象のTexture管理Object
 *
 * @retval true Allocation、OpenGL Texture Handleおよび生成設定が有効
 * @retval false Texture管理Objectが無効
 *
 * @note OpenGL APIを使用したTextureの存在確認やBinding状態の確認は行わない。
 */
static bool gl33_texture_is_valid(const renderer_backend_texture_t* texture_handle_) {
    if(NULL == texture_handle_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(texture_handle_)) {
        return false;
    }
    if(0 == texture_handle_->handle) {
        return false;
    }
    if(!texture_gpu_config_is_valid(&texture_handle_->config)) {
        return false;
    }
    return true;
}
