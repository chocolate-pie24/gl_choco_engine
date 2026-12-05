// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @ingroup renderer
 *
 * @file renderer_backend_gpu_buffer.h
 * @author chocolate-pie24
 * @brief renderer_backendが保有するGPU Buffer機能の窓口を上位層に提供する
 *
 * @date 2026-02-23
 *
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_RENDERER_BACKEND_GPU_BUFFER_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_RENDERER_BACKEND_GPU_BUFFER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"

typedef struct renderer_backend_context renderer_backend_context_t; /**< Renderer Backend内部状態管理構造体前方宣言 */

/**
 * @brief Renderer Backend GPU Bufferを生成する
 *
 * @details
 * backend_context_が保持するGPU Buffer vtableを使用し、
 * GPU Buffer管理Objectのメモリを確保する。
 *
 * GL33 Concreteでは、管理Objectの確保後に
 * glGenBuffers()を呼び出してGPU Buffer Handleの生成を要求する。
 *
 * 現在の実装では、glGenBuffers()の結果や
 * OpenGL側のError Stateを検証しない。
 *
 * したがって、本APIのSUCCESSは、
 * OpenGL側のResource Stateが正常であることまで
 * 保証するものではない。
 *
 * 生成したGPU Buffer管理Objectは、
 * renderer_backend_gpu_buffer_destroy()で破棄する。
 *
 * @param[in] backend_context_
 * GPU Buffer vtableを保持するRenderer Backend Context
 *
 * @param[out] out_gpu_buffer_
 * 生成されたGPU Buffer管理Objectの格納先。
 * 呼び出し前に*out_gpu_buffer_はNULLでなければならない。
 *
 * @retval RENDERER_BACKEND_SUCCESS
 * GPU Buffer管理Objectの生成処理が成功した
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT
 * backend_context_またはout_gpu_buffer_がNULL、
 * 下位Allocator由来の引数不正も含む。
 *
 * @retval RENDERER_BACKEND_BAD_OPERATION 以下のいずれか
 * - 下位Allocatorの操作条件を満たしていない
 * - *out_gpu_buffer_が非NULL
 *
 * @retval RENDERER_BACKEND_NO_MEMORY
 * GPU Buffer管理Objectのメモリを確保できなかった
 *
 * @retval RENDERER_BACKEND_LIMIT_EXCEEDED
 * 下位Allocatorの管理上限を超えた
 *
 * @retval RENDERER_BACKEND_OVERFLOW
 * 下位Allocatorで算術overflowが検出された
 *
 * @retval RENDERER_BACKEND_DATA_CORRUPTED
 * - GPU Buffer vtableが設定されていない
 * - 下位Allocatorで内部データ破損が検出された
 *
 * @retval RENDERER_BACKEND_UNDEFINED_ERROR
 * 下位Allocatorから未定義または変換対象外の結果を受け取った
 */
renderer_backend_result_t renderer_backend_gpu_buffer_create(renderer_backend_context_t* backend_context_, renderer_backend_gpu_buffer_t** out_gpu_buffer_);

/**
 * @brief Renderer Backend GPU Bufferを破棄する
 *
 * @details
 * backend_context_が保持するGPU Buffer vtableを使用し、
 * Concrete側のGPU Buffer破棄処理を呼び出す。
 *
 * GL33 Concreteでは、OpenGLのGPU Buffer Handleの削除を要求し、
 * GPU Buffer管理Objectのメモリ解放を行う。
 *
 * backend_context_がNULL、またはGPU Buffer vtableがNULLの場合は、破棄処理を行わずに終了する。
 *
 * gpu_buffer_または*gpu_buffer_がNULLの場合も、何も行わない。
 *
 * 有効なBackend ContextとGPU Buffer管理Objectを指定した場合、
 * Concrete側の破棄処理を実行し、*gpu_buffer_をNULLへ設定する。
 *
 * 現在の実装では、OpenGL側の削除結果および
 * General Allocatorによる解放結果を
 * 呼び出し側へ通知しない。
 *
 * @param[in] backend_context_
 * GPU Buffer破棄用vtableを保持するRenderer Backend Context
 *
 * @param[in,out] gpu_buffer_
 * 破棄するGPU Buffer管理Objectを保持するpointerの格納先
 */
void renderer_backend_gpu_buffer_destroy(renderer_backend_context_t* backend_context_, renderer_backend_gpu_buffer_t** gpu_buffer_);

/**
 * @brief GPU Bufferをbindする
 *
 * @param[in] backend_context_ bind用vtable保有構造体インスタンスへのポインタ
 * @param[in] gpu_buffer_ bind対象GPU Bufferハンドル構造体インスタンスへのポインタ
 * @param[in] target_ 対象GPU Buffer種別
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT 以下のいずれか
 * - backend_context_ == NULL
 * - gpu_buffer_ == NULL
 * - target_が無効
 * @retval RENDERER_BACKEND_BAD_OPERATION GPU Buffer Handleが0である
 * @retval RENDERER_BACKEND_DATA_CORRUPTED GPU Buffer vtableが設定されていない
 * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
 */
renderer_backend_result_t renderer_backend_gpu_buffer_bind(const renderer_backend_context_t* backend_context_, const renderer_backend_gpu_buffer_t* gpu_buffer_, gpu_buffer_target_t target_);

/**
 * @brief GPU Bufferをunbindする
 *
 * @note 特定のGPU Bufferを指定してunbindするAPIではなく、指定されたBuffer TargetのBindingを解除するAPIである。
 *
 * @param[in] backend_context_ unbind用vtable保有構造体インスタンスへのポインタ
 * @param[in] target_ 対象GPU Buffer種別
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT backend_context_ == NULLまたはtaret_が無効
 * @retval RENDERER_BACKEND_DATA_CORRUPTED GPU Buffer vtableが設定されていない
 * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
 */
renderer_backend_result_t renderer_backend_gpu_buffer_unbind(const renderer_backend_context_t* backend_context_, gpu_buffer_target_t target_);

/**
 * @brief Bind中のGPU BufferにBuffer領域を確保し、必要に応じてデータを転送する
 *
 * @details
 * Storage操作用のBuffer TargetにBindされているGPU Bufferに対し、Buffer Storageの確保を要求する。
 *
 * load_data_がNULLでない場合は、
 * 指定されたデータを初期内容として渡す。
 *
 * load_data_がNULLの場合は、初期データを指定せずに
 * Buffer Storageの確保を要求する。
 *
 * 現在の実装では、OpenGL側の実行結果を検証しない。
 *
 * @warning
 * 本APIを呼び出す前に対象のGPU Bufferをbindしておくこと。
 * 本API自身はbind状態を検証しない。
 *
 * @param[in] backend_context_
 * GPU Buffer操作用vtableを保持するRenderer Backend Context
 *
 * @param[in] load_size_
 * 確保するBuffer Storageのサイズ(byte)。0は指定できない。
 *
 * @param[in] load_data_
 * 初期データへのpointer。NULLを許可する。
 *
 * @param[in] usage_
 * Buffer用途を表すbuffer_usage_t
 *
 * @retval RENDERER_BACKEND_SUCCESS
 * OpenGLへのBuffer確保／転送要求を実行した
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT
 * backend_context_がNULL、またはload_size_が0
 *
 * @retval RENDERER_BACKEND_DATA_CORRUPTED
 * GPU Buffer vtableが設定されていない
 *
 * @retval RENDERER_BACKEND_RUNTIME_ERROR
 * usage_がサポート対象外の値である
 */
renderer_backend_result_t renderer_backend_gpu_buffer_load(const renderer_backend_context_t* backend_context_, size_t load_size_, const void* load_data_, buffer_usage_t usage_);

/**
 * @brief 生成済みのGPU側Buffer Storageに対し、転送位置を指定してデータを転送する
 *
 * @warning 本APIを呼び出す前に対象のGPU BufferをTRANSFER Targetにbindしておくこと
 *
 * @param[in] backend_context_ 転送用vtable保有構造体インスタンスへのポインタ
 * @param[in] offset_ Buffer Storageの先頭から転送開始位置までのオフセット(byte)
 * @param[in] size_ データ転送サイズ(byte)
 * @param[in] load_data_ 転送するデータへのポインタ
 *
 * @retval RENDERER_BACKEND_INVALID_ARGUMENT 以下のいずれか
 * - backend_context_ == NULL
 * - load_data_ == NULL
 * - size_ == 0
 * @retval RENDERER_BACKEND_DATA_CORRUPTED
 * GPU Buffer vtableが設定されていない
 * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
 */
renderer_backend_result_t renderer_backend_gpu_buffer_subload(const renderer_backend_context_t* backend_context_, size_t offset_, size_t size_, const void* load_data_);

/**
 * @brief Renderer Backend GPU Bufferの構造的妥当性を検証する
 *
 * @details
 * 次の条件を検証する。
 *
 * - gpu_buffer_がNULLではない
 * - Renderer Backend Contextがvalidである
 * - Concrete側のGPU Buffer Validatorがtrueを返す
 *
 * 現在のGL33 Concreteでは、GPU Buffer Handleが0ではないことを
 * 構造的妥当性の条件とする。
 *
 * Renderer Backend ContextのValidationでは、
 * Shader、VAO、GPU Buffer、Textureの各vtableの
 * 整合性も検証する。
 *
 * 本関数はglIsBuffer()等による
 * OpenGL側のResource存在確認を行わない。
 *
 * @param[in] backend_context_
 * 検証対象のRenderer Backend Context
 *
 * @param[in] gpu_buffer_
 * 検証対象のGPU Buffer管理Object
 *
 * @retval true
 * 検査対象の構造的妥当性が成立している
 *
 * @retval false
 * 検査対象の構造的妥当性が成立していない
 *
 * @note
 * 本関数はRenderer Backend Contextおよび
 * GPU Buffer管理Objectを変更しない。
 */
bool renderer_backend_gpu_buffer_is_valid(const renderer_backend_context_t* backend_context_, const renderer_backend_gpu_buffer_t* gpu_buffer_);

#ifdef __cplusplus
}
#endif
#endif
