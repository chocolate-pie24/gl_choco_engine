// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

/**
 * @ingroup renderer
 *
 * @file renderer_backend_gpu_buffer_vtable.h
 * @author chocolate-pie24
 * @brief GPU Bufferモジュールが提供する機能をグラフィックスAPIによって差し替え可能な仮想関数テーブルを提供する
 *
 * @note renderer_backendはStrategyパターンによるグラフィックスAPI抽象化を行っている。
 * renderer_backend_gpu_buffer_vtableはGPU Buffer機能についてのStrategy Interfaceに相当する。
 *
 * @note 本モジュールのリソース管理責務はモジュールが負う。ユーザー側でのメモリ確保、解放は行わないこと。
 *
 * @date 2026-02-06
 *
 */
#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_VTABLES_RENDERER_BACKEND_GPU_BUFFER_VTABLE_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_BACKEND_VTABLES_RENDERER_BACKEND_GPU_BUFFER_VTABLE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"

typedef renderer_backend_result_t (*pfn_gpu_buffer_create)(renderer_backend_gpu_buffer_t** out_gpu_buffer_);                                /**< renderer_gpu_buffer_vtableが保持するgpu_buffer_createの前方宣言 */
typedef void                      (*pfn_gpu_buffer_destroy)(renderer_backend_gpu_buffer_t** gpu_buffer_);                                   /**< renderer_gpu_buffer_vtableが保持するgpu_buffer_destroyの前方宣言 */
typedef renderer_backend_result_t (*pfn_gpu_buffer_bind)(const renderer_backend_gpu_buffer_t* gpu_buffer_, gpu_buffer_target_t target_);    /**< renderer_gpu_buffer_vtableが保持するgpu_buffer_bindの前方宣言 */
typedef renderer_backend_result_t (*pfn_gpu_buffer_unbind)(gpu_buffer_target_t target_);                                                    /**< renderer_gpu_buffer_vtableが保持するgpu_buffer_unbindの前方宣言 */
typedef renderer_backend_result_t (*pfn_gpu_buffer_load)(size_t load_size_, const void* load_data_, buffer_usage_t usage_);                 /**< renderer_gpu_buffer_vtableが保持するgpu_buffer_loadの前方宣言 */
typedef renderer_backend_result_t (*pfn_gpu_buffer_subload)(size_t offset_, size_t size_, const void* load_data_);                          /**< renderer_gpu_buffer_vtableが保持するgpu_buffer_subloadの前方宣言 */
typedef bool                      (*pfn_gpu_buffer_is_valid)(const renderer_backend_gpu_buffer_t* gpu_buffer_);

/**
 * @brief GPU Buffer機能仮想関数テーブル
 *
 */
typedef struct renderer_gpu_buffer_vtable {
    /**
     * @brief GPU Buffer構造体インスタンスのメモリを確保し、GPU Bufferハンドルを生成する
     *
     * @param[out] out_gpu_buffer_ renderer_backend_gpu_buffer_t構造体インスタンスへのダブルポインタ
     *
     * @retval RENDERER_BACKEND_INVALID_ARGUMENT 以下のいずれか
     * - out_gpu_buffer_がNULL
     * @retval RENDERER_BACKEND_NO_MEMORY メモリ確保失敗
     * @retval RENDERER_BACKEND_UNDEFINED_ERROR メモリ確保時に不明なエラーが発生
     * @retval RENDERER_BACKEND_LIMIT_EXCEEDED メモリ管理システムのシステム使用可能範囲上限を超過
     * @retval RENDERER_BACKEND_BAD_OPERATION メモリシステム未初期化または*out_gpu_buffer_が非NULL
     * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
     */
    pfn_gpu_buffer_create gpu_buffer_create;

    /**
     * @brief renderer_backend_gpu_buffer_t構造体インスタンスのメモリを解放し、GPU Bufferも削除する
     *
     * @param[in,out] gpu_buffer_ renderer_backend_gpu_buffer_t構造体インスタンスへのダブルポインタ
     */
    pfn_gpu_buffer_destroy gpu_buffer_destroy;

    /**
     * @brief GPU Bufferをbindする
     *
     * @param[in] gpu_buffer_ bind対象gpu_buffer
     * @param[in] target_ bind対象GPU Buffer種別
     *
     * @retval RENDERER_BACKEND_INVALID_ARGUMENT gpu_buffer_ == NULLまたはtarget_が無効
     * @retval RENDERER_BACKEND_BAD_OPERATION 未初期化のgpu_buffer_が渡された
     * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
     */
    pfn_gpu_buffer_bind gpu_buffer_bind;

    /**
     * @brief GPU Bufferをunbindする
     *
     * @note 特定のGPU Bufferを指定してunbindするAPIではなく、指定されたBuffer TargetのBindingを解除するAPIである。
     *
     * @param[in] target_ bind対象GPU Buffer種別
     *
     * @retval RENDERER_BACKEND_INVALID_ARGUMENT target_が無効
     * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
     */
    pfn_gpu_buffer_unbind gpu_buffer_unbind;

    /**
     * @brief GPU側Buffer Storageを生成し、データを転送する
     *
     * @warning 本APIを呼び出す前に対象のGPU BufferをTRANSFER Targetにbindしておくこと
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
    pfn_gpu_buffer_load gpu_buffer_load;

    /**
     * @brief 生成済みのGPU側Buffer Storageに対し、転送位置を指定してデータを転送する
     *
     * @warning 本APIを呼び出す前に対象のGPU BufferをTRANSFER Targetにbindしておくこと
     *
     * @param[in] offset_ Buffer Storageの先頭から転送開始位置までのオフセット(byte)
     * @param[in] size_ データ転送サイズ(byte)
     * @param[in] load_data_ 転送するデータへのポインタ
     *
     * @retval RENDERER_BACKEND_INVALID_ARGUMENT 以下のいずれか
     * - load_data_ == NULL
     * - size_ == 0
     * @retval RENDERER_BACKEND_SUCCESS 処理に成功し、正常終了
     */
    pfn_gpu_buffer_subload gpu_buffer_subload;

    pfn_gpu_buffer_is_valid gpu_buffer_is_valid;
} renderer_gpu_buffer_vtable_t;

#ifdef __cplusplus
}
#endif
#endif
