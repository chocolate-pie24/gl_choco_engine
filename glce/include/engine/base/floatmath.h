// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24
// AI(ChatGPT) Generated

/** @ingroup base
 *
 * @file floatmath.h
 * @brief 浮動小数点演算、近似比較および安全な整数型変換を行うAPI
 *
 * @details
 * 通常演算およびPredicateは事前条件の検証を行わない。
 * 事前条件の成立は呼び出し元の責務とする。
 * Checked Conversionは小数部分をゼロ方向へ切り捨てた整数を変換結果とする。
 * NULL Output、NaN、Inf、または変換結果が出力型の表現範囲外である場合は、
 * Outputを変更せずfalseを返す。成功した場合のみOutputを書き換えtrueを返す。
 * 非NULLのOutputは書き込み可能な出力型のObjectを指すこと。
 * GLCE固有の比較閾値やSemantic Validationは呼び出し元で管理する。
 * NaN / Infの挙動は通常のIEEE 754浮動小数点演算を前提とする。
 * 各APIの検査方針はBuild Modeによらない。Message出力やMemory Allocationは行わない。
 */
#ifndef GLCE_ENGINE_BASE_FLOATMATH_H
#define GLCE_ENGINE_BASE_FLOATMATH_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================
// Comparison Predicate.
// ============================================================

/**
 * @brief float型の2値を絶対誤差により近似比較する。
 * @param[in] a_ 比較対象の値。
 * @param[in] b_ 比較対象の値。
 * @param[in] tolerance_ 許容絶対誤差。
 * @return 絶対差がtolerance_以下の場合はtrue。それ以外はfalse。
 * @pre tolerance_は有限かつ0以上であること。
 * @note NaNを含む比較および無限大を含む比較はfalseとなる。
 */
static inline bool float_is_nearly_equal(float a_, float b_, float tolerance_) {
    const float diff = (a_ > b_) ? (a_ - b_) : (b_ - a_);
    return diff <= tolerance_;
}

/**
 * @brief double型の2値を絶対誤差により近似比較する。
 * @param[in] a_ 比較対象の値。
 * @param[in] b_ 比較対象の値。
 * @param[in] tolerance_ 許容絶対誤差。
 * @return 絶対差がtolerance_以下の場合はtrue。それ以外はfalse。
 * @pre tolerance_は有限かつ0以上であること。
 * @note NaNを含む比較および無限大を含む比較はfalseとなる。
 */
static inline bool double_is_nearly_equal(double a_, double b_, double tolerance_) {
    const double diff = (a_ > b_) ? (a_ - b_) : (b_ - a_);
    return diff <= tolerance_;
}

// ============================================================
// Range Operations.
// ============================================================

/**
 * @brief float型の値を指定範囲に制限する。
 * @param[in] value_ 制限対象の値。
 * @param[in] min_ 下限値。
 * @param[in] max_ 上限値。
 * @return 下限未満ならmin_、上限超過ならmax_、それ以外はvalue_。
 * @pre min_ <= max_
 * @note value_がNaNの場合はそのまま返す。有限な上下限に対し、Infは対応する境界値を返す。
 */
static inline float float_clamp(float value_, float min_, float max_) {
    if(value_ > max_) {
        return max_;
    }
    if(value_ < min_) {
        return min_;
    }
    return value_;
}

// ============================================================
// Checked Conversion.
// ============================================================

/**
 * @brief floatからint8_tへ変換する。
 * @param[in] value_ 変換対象の値。
 * @param[out] out_result_ 変換結果の出力先。
 * @retval true 変換成功。
 * @retval false NULL Output、NaN / Inf、または切り捨て後の値が表現範囲外。Outputは変更しない。
 */
static inline bool float_to_i8_checked(float value_, int8_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    // ゼロ方向への切り捨て後に表現可能となる入力範囲。NaN / Infも排除する。
    if(!(value_ > (float)INT8_MIN - 1.0f && value_ < (float)INT8_MAX + 1.0f)) {
        return false;
    }
    *out_result_ = (int8_t)value_;
    return true;
}

/**
 * @brief doubleからint32_tへ変換する。
 * @param[in] value_ 変換対象の値。
 * @param[out] out_result_ 変換結果の出力先。
 * @retval true 変換成功。
 * @retval false NULL Output、NaN / Inf、または切り捨て後の値が表現範囲外。Outputは変更しない。
 */
static inline bool double_to_i32_checked(double value_, int32_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if(!(value_ > (double)INT32_MIN - 1.0 && value_ < (double)INT32_MAX + 1.0)) {
        return false;
    }
    *out_result_ = (int32_t)value_;
    return true;
}

/**
 * @brief floatからint32_tへ変換する。
 * @param[in] value_ 変換対象の値。
 * @param[out] out_result_ 変換結果の出力先。
 * @retval true 変換成功。
 * @retval false NULL Output、NaN / Inf、または切り捨て後の値が表現範囲外。Outputは変更しない。
 */
static inline bool float_to_i32_checked(float value_, int32_t* out_result_) {
    // INT32_MAXをfloatへ変換すると上方へ丸められる場合があるため、doubleで検査する。
    return double_to_i32_checked((double)value_, out_result_);
}

/**
 * @brief doubleからsize_tへ変換する。
 * @param[in] value_ 変換対象の値。
 * @param[out] out_result_ 変換結果の出力先。
 * @retval true 変換成功。
 * @retval false NULL Output、NaN / Inf、または切り捨て後の値が表現範囲外。Outputは変更しない。
 * @note -1より大きく0未満の値は、ゼロ方向への切り捨てにより0へ変換する。
 */
static inline bool double_to_size_checked(double value_, size_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    // SIZE_MAX + 1に相当する2の冪乗を、整数のOverflowやSIZE_MAXの丸めを避けて算出する。
    const double upper_bound = (double)(SIZE_MAX / 2 + 1) * 2.0;
    if(!(value_ > -1.0 && value_ < upper_bound)) {
        return false;
    }
    *out_result_ = (size_t)value_;
    return true;
}

#ifdef __cplusplus
}
#endif
#endif
