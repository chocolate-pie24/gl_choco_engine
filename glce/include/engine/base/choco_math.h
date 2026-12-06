// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24
// AI(ChatGPT) Generated

/** @ingroup base
 *
 * @file choco_math.h
 * @brief 数学定数およびScalar数学演算を提供するAPI。
 *
 * @details
 * 角度の単位変換など、数学的な意味を持つScalar演算を扱う。
 * 事前条件の検証や角度の正規化は行わない。
 * NaN / Infや演算結果の表現範囲は呼び出し元が必要に応じて管理する。
 */
#ifndef GLCE_ENGINE_BASE_CHOCO_MATH_H
#define GLCE_ENGINE_BASE_CHOCO_MATH_H

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================
// Mathematical Constants.
// ============================================================

/** @brief float型の円周率。 */
#define CHOCO_PI 3.14159265358979f

// ============================================================
// Numerical Tolerances.
// ============================================================

/** @brief float型の近似比較に使用する共通の許容絶対誤差。 */
#define FLOAT_EQUAL_EPS 1.0e-6f

/** @brief double型の近似比較に使用する共通の許容絶対誤差。 */
#define DOUBLE_EQUAL_EPS 1.0e-6

// ============================================================
// Angle Conversion.
// ============================================================

/**
 * @brief 度単位の角度をラジアンへ変換する。
 * @param[in] deg_ 度単位の角度。
 * @return ラジアン単位の角度。
 */
static inline float float_deg_to_rad(float deg_) {
    return (deg_ / 360.0f) * 2.0f * CHOCO_PI;
}

/**
 * @brief ラジアン単位の角度を度へ変換する。
 * @param[in] rad_ ラジアン単位の角度。
 * @return 度単位の角度。
 *
 * @note 演算結果がfloatの表現範囲を超える場合がある。
 */
static inline float float_rad_to_deg(float rad_) {
    return (rad_ / 2.0f / CHOCO_PI) * 360.0f;
}

#ifdef __cplusplus
}
#endif
#endif
