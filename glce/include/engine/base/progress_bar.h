// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24
// AI(ChatGPT) Generated

#ifndef GLCE_ENGINE_BASE_PROGRESS_BAR_H
#define GLCE_ENGINE_BASE_PROGRESS_BAR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Progress Bar文字列を生成する
 *
 * value_ / capacity_の比率に基づき、指定された幅の
 * Progress Bar文字列を生成する。
 *
 * 使用済み部分を'='、未使用部分を半角Spaceで表現し、
 * 両端を'['および']'で囲む。
 * 使用済み部分の文字数の算出では端数を切り捨てる。
 *
 * 本APIは動的メモリ確保および文字列の出力を行わない。
 *
 * @param[in] value_ 現在の使用量
 * @param[in] capacity_ 最大容量
 * @param[in] width_ 両端の括弧を除いたProgress Barの文字数
 * @param[out] out_str_ 生成した文字列の格納先
 * @param[in] out_str_size_ 格納先のサイズ（Byte）
 *
 * @pre capacity_ > 0
 * @pre value_ <= capacity_
 * @pre width_ > 0
 * @pre out_str_ != NULL
 * @pre width_ + 3がsize_tの表現範囲内であること
 * @pre out_str_size_ >= width_ + 3
 *
 * @retval true 文字列の生成に成功
 * @retval false 事前条件違反
 *
 * @post 成功時、out_str_にNULL終端された文字列が格納される。
 * @post 失敗時、out_str_の内容は変更されない。
 */
bool progress_bar_generate(size_t value_, size_t capacity_, size_t width_, char* out_str_, size_t out_str_size_);

#ifdef __cplusplus
}
#endif
#endif
