// SPDX-License-Identifier: MIT
// Copyright (c) 2025 chocolate-pie24

/**
 * @ingroup renderer
 *
 * @file gl33_gpu_buffer.c
 * @author chocolate-pie24
 * @brief OpenGL 3.3によるRenderer Backend GPU BufferのConcrete実装
 *
 * @details
 * Renderer Backend GPU Bufferのvtableに対応する
 * OpenGL 3.3固有の処理を提供する。
 *
 * GPU Buffer Handleの生成、削除、bind、unbind、
 * buffer領域の確保、およびデータ転送を担当する。
 *
 * GPU Bufferの内部表現にはOpenGLのGLuintを使用する。
 *
 * 現在の実装では、個々のOpenGL API呼び出しに対して
 * glGetError()による実行結果の検証を行わない。
 *
 * @date 2025-12-19
 */
#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_gpu_buffer.h"

#include <stddef.h>
#include <stdbool.h>

#include <GL/glew.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/core/renderer_backend_err_utils.h"
#include "engine/systems/renderer/renderer_backend/vtables/renderer_backend_gpu_buffer_vtable.h"

/**
 * @brief GPU Bufferモジュール内部状態管理構造体
 *
 */
struct renderer_backend_gpu_buffer {
    GLuint gpu_buffer_handle;  /**< OpenGL Buffer Object Handle */
};

static renderer_backend_result_t gl33_gpu_buffer_create(renderer_backend_gpu_buffer_t** out_gpu_buffer_);
static void gl33_gpu_buffer_destroy(renderer_backend_gpu_buffer_t** gpu_buffer_);
static renderer_backend_result_t gl33_gpu_buffer_bind(const renderer_backend_gpu_buffer_t* gpu_buffer_, gpu_buffer_target_t target_);
static renderer_backend_result_t gl33_gpu_buffer_unbind(gpu_buffer_target_t target_);
static renderer_backend_result_t gl33_gpu_buffer_load(size_t load_size_, const void* load_data_, buffer_usage_t usage_);
static renderer_backend_result_t gl33_gpu_buffer_subload(size_t offset_, size_t size_, const void* load_data_);

static bool resolve_buffer_target(gpu_buffer_target_t target_, GLenum* out_target_);

static void mock_glGenBuffers(GLsizei n_, GLuint* buffer_);
static void mock_glBindBuffer(GLenum target_, GLuint buffer_);
static void mock_glDeleteBuffers(GLsizei n_, const GLuint* buffer_);
static void mock_glBufferData(GLenum target_, GLsizeiptr size_, const void* data_, GLenum usage_);
static void mock_glBufferSubData(GLenum target, GLintptr offset_, GLsizeiptr size_, const void * data_);

static bool gl33_gpu_buffer_is_valid(const renderer_backend_gpu_buffer_t* gpu_buffer_);

static const renderer_gpu_buffer_vtable_t s_gl33_gpu_buffer_vtable = {
    .gpu_buffer_create = gl33_gpu_buffer_create,
    .gpu_buffer_destroy = gl33_gpu_buffer_destroy,
    .gpu_buffer_bind = gl33_gpu_buffer_bind,
    .gpu_buffer_unbind = gl33_gpu_buffer_unbind,
    .gpu_buffer_load = gl33_gpu_buffer_load,
    .gpu_buffer_subload = gl33_gpu_buffer_subload,
    .gpu_buffer_is_valid = gl33_gpu_buffer_is_valid,
};  /**< OpenGL3.3用GPU Buffer操作仮想関数テーブル */

const renderer_gpu_buffer_vtable_t* gl33_gpu_buffer_vtable_get(void) {
    // TODO: 外部からの失敗注入についてどうするか考える
    return &s_gl33_gpu_buffer_vtable;
}

/**
 * @brief GPU Buffer構造体インスタンスのメモリを確保し、GPU Bufferハンドルを生成する
 *
 * @param[out] out_gpu_buffer_ renderer_backend_gpu_buffer_t構造体インスタンスへのダブルポインタ
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT out_gpu_buffer_がNULL
 * @retval RENDERER_BACKEND_NO_MEMORY メモリ確保失敗
 * @retval RENDERER_BACKEND_UNDEFINED_ERROR メモリ確保時に不明なエラーが発生
 * @retval RENDERER_BACKEND_LIMIT_EXCEEDED メモリ管理システムのシステム使用可能範囲上限を超過
 * @retval RENDERER_BACKEND_BAD_OPERATION メモリシステム未初期化または*out_gpu_buffer_が非NULL
 * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
 */
static renderer_backend_result_t gl33_gpu_buffer_create(renderer_backend_gpu_buffer_t** out_gpu_buffer_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    renderer_backend_gpu_buffer_t* tmp_gpu_buffer = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(out_gpu_buffer_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_gpu_buffer_, ret, RENDERER_BACKEND_BAD_OPERATION);

    ret_general_allocator = general_allocator_allocate(sizeof(renderer_backend_gpu_buffer_t), GENERAL_ALLOCATOR_MEMORY_TAG_GPU_BUFFER, (void**)&tmp_gpu_buffer);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = renderer_backend_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("gl33_gpu_buffer_create(%s) - general_allocator_allocate failed.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    mock_glGenBuffers(1, &tmp_gpu_buffer->gpu_buffer_handle);

    *out_gpu_buffer_ = tmp_gpu_buffer;

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief renderer_backend_gpu_buffer_t構造体インスタンスのメモリを解放し、OpenGLContext内のGPU Bufferも削除する
 *
 * @param[in,out] gpu_buffer_ renderer_backend_gpu_buffer_t構造体インスタンスへのダブルポインタ
 */
static void gl33_gpu_buffer_destroy(renderer_backend_gpu_buffer_t** gpu_buffer_) {
    if(NULL == gpu_buffer_) {
        goto cleanup;
    }
    if(NULL == *gpu_buffer_) {
        goto cleanup;
    }
    mock_glDeleteBuffers(1, &(*gpu_buffer_)->gpu_buffer_handle);

    general_allocator_free((void**)gpu_buffer_, GENERAL_ALLOCATOR_MEMORY_TAG_GPU_BUFFER);

    *gpu_buffer_ = NULL;

cleanup:
    return;
}

/**
 * @brief glBindBuffer APIのラッパーAPI
 * @note 当面はglGetErrorをAPI個別に実行するつもりはないので成功するが、将来的に個別にエラー処理を行う可能性を考慮し、返り値をエラーコードにする
 *
 * @param[in] gpu_buffer_ bind対象gpu_buffer
 * @param[in] target_ bind対象GPU Buffer種別
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT gpu_buffer_ == NULLまたはtarget_が無効
 * @retval RENDERER_BACKEND_BAD_OPERATION 未初期化のgpu_buffer_が渡された
 * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
 */
static renderer_backend_result_t gl33_gpu_buffer_bind(const renderer_backend_gpu_buffer_t* gpu_buffer_, gpu_buffer_target_t target_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    GLenum gl_target = GL_NONE;

    IF_ARG_NULL_GOTO_CLEANUP(gpu_buffer_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(0 == gpu_buffer_->gpu_buffer_handle) {
        ret = RENDERER_BACKEND_BAD_OPERATION;
        ERROR_MESSAGE("gl33_gpu_buffer_bind(%s) - Provided gpu_buffer_ is not initialized.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    if(!resolve_buffer_target(target_, &gl_target)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_gpu_buffer_bind(%s) - Provided target_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    mock_glBindBuffer(gl_target, gpu_buffer_->gpu_buffer_handle);

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief GPU Buffer unbind処理
 *
 * @param[in] target_ bind対象GPU Buffer種別
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT target_が無効
 * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
 */
static renderer_backend_result_t gl33_gpu_buffer_unbind(gpu_buffer_target_t target_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    GLenum gl_target = GL_NONE;

    if(!resolve_buffer_target(target_, &gl_target)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_gpu_buffer_unbind(%s) - Provided target_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    mock_glBindBuffer(gl_target, 0);

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief GPU側Buffer Storageを生成し、データを転送する
 *
 * @warning 本APIを呼び出す前に必ず対象のGPU Bufferをbindしておくこと
 * @note load_data_ == NULLの場合はBuffer Storageの生成のみを行い、データの転送は行わない
 *
 * @param[in] load_size_ Buffer Storageサイズ(byte)
 * @param[in] load_data_ 転送元データへのポインタ
 * @param[in] usage_ バッファ使用方法種別
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT load_size_ == 0
 * @retval RENDERER_BACKEND_RUNTIME_ERROR 規定値外のusage_
 * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
 */
static renderer_backend_result_t gl33_gpu_buffer_load(size_t load_size_, const void* load_data_, buffer_usage_t usage_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    if(0 == load_size_) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_gpu_buffer_load(%s) - Provided load_size_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    switch(usage_) {
    case BUFFER_USAGE_STATIC:
        mock_glBufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)load_size_, load_data_, GL_STATIC_DRAW);
        break;
    case BUFFER_USAGE_DYNAMIC:
        mock_glBufferData(GL_COPY_WRITE_BUFFER, (GLsizeiptr)load_size_, load_data_, GL_DYNAMIC_DRAW);
        break;
    default:
        ERROR_MESSAGE("gl33_gpu_buffer_load(%s) - Provided usage_ is not valid.", renderer_backend_result_to_str(RENDERER_BACKEND_RUNTIME_ERROR));
        ret = RENDERER_BACKEND_RUNTIME_ERROR;
        goto cleanup;
    }

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief 生成済みのGPU側Buffer Storageに対し、転送位置を指定してデータを転送する
 *
 * @warning 本APIを呼び出す前に必ず対象のGPU Bufferをbindしておくこと
 *
 * @param[in] offset_ Buffer Storageの先頭から転送開始位置までのオフセット(byte)
 * @param[in] size_ データ転送サイズ(byte)
 * @param[in] load_data_ 転送する頂点情報配列へのポインタ
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT 以下のいずれか
 * - load_data_ == NULL
 * - size_ == 0
 * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
 */
static renderer_backend_result_t gl33_gpu_buffer_subload(size_t offset_, size_t size_, const void* load_data_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(load_data_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    if(0 == size_) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_gpu_buffer_subload(%s) - Provided size_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    mock_glBufferSubData(GL_COPY_WRITE_BUFFER, (GLintptr)offset_, (GLsizeiptr)size_, load_data_);

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

static bool resolve_buffer_target(gpu_buffer_target_t target_, GLenum* out_target_) {
    if(NULL == out_target_) {
        return false;
    }
    switch(target_) {
    case GPU_BUFFER_TARGET_INDEX:
        *out_target_ = GL_ELEMENT_ARRAY_BUFFER;
        return true;
    case GPU_BUFFER_TARGET_TRANSFER:
        *out_target_ = GL_COPY_WRITE_BUFFER;
        return true;
    case GPU_BUFFER_TARGET_VERTEX:
        *out_target_ = GL_ARRAY_BUFFER;
        return true;
    default:
        return false;
    }
}

static void NO_COVERAGE mock_glGenBuffers(GLsizei n_, GLuint* buffer_) {
    glGenBuffers(n_, buffer_);
}

static void NO_COVERAGE mock_glBindBuffer(GLenum target_, GLuint buffer_) {
    glBindBuffer(target_, buffer_);
}

static void NO_COVERAGE mock_glDeleteBuffers(GLsizei n_, const GLuint* buffer_) {
    glDeleteBuffers(n_, buffer_);
}

static void NO_COVERAGE mock_glBufferData(GLenum target_, GLsizeiptr size_, const void* data_, GLenum usage_) {
    glBufferData(target_, size_, data_, usage_);
}

static void NO_COVERAGE mock_glBufferSubData(GLenum target, GLintptr offset_, GLsizeiptr size_, const void * data_) {
    glBufferSubData(target, offset_, size_, data_);
}

/**
 * @brief GL33 ConcreteのGPU Buffer管理Objectの構造的妥当性を検証する
 *
 * @details
 * GPU Buffer管理構造体がNULLではないことと、
 * 保持するOpenGL GPU Bufferハンドルが0ではないことを確認する。
 *
 * @note OpenGL APIを使用したGPUリソースの存在確認や、
 * GPU BufferのBind状態、Buffer容量の確認は行わない。
 *
 * @param[in] gpu_buffer_ 検証対象のGPU Buffer管理Object
 *
 * @retval true 内部状態が妥当
 * @retval false 以下のいずれか
 * - gpu_buffer_がNULL
 * - gpu_buffer_handleが0
 */
static bool gl33_gpu_buffer_is_valid(const renderer_backend_gpu_buffer_t* gpu_buffer_) {
    if(NULL == gpu_buffer_) {
        return false;
    }
    if(0 == gpu_buffer_->gpu_buffer_handle) {
        return false;
    }

    return true;
}
