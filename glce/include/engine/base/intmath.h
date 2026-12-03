// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24
// AI(ChatGPT) Generated

/** @ingroup base
 *
 * @file intmath.h
 * @brief 整数演算、境界への丸め、整数型変換を安全に行うAPI
 *
 * @details
 * Checked ArithmeticおよびChecked Conversionは、処理に成功した場合のみOutputを書き換え、trueを返す。
 * NULL Output、または演算・変換結果が出力型の表現範囲外である場合は、Outputを変更せずfalseを返す。
 * 非NULLのOutputは書き込み可能な出力型のObjectを指すこと。
 * Rounding APIは事前条件の検証を行わず、演算結果を直接返す。
 * 事前条件の成立は呼び出し元の責務とする。
 * Predicateは条件が成立する場合にtrue、不成立または不正な境界値の場合にfalseを返す。
 * 各APIの検査方針はBuild Modeによらない。Message出力やMemory Allocationは行わない。
 */
#ifndef GLCE_ENGINE_BASE_INTMATH_H
#define GLCE_ENGINE_BASE_INTMATH_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================
// Checked Arithmetic.
// ============================================================

/** @brief size_tの加算を行う。表現範囲外の場合はfalseを返す。 */
static inline bool size_add_checked(size_t a_, size_t b_, size_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if((SIZE_MAX - b_) < a_) {
        return false;
    }
    *out_result_ = a_ + b_;
    return true;
}

/** @brief size_tの減算を行う。結果が負になる場合はfalseを返す。 */
static inline bool size_sub_checked(size_t a_, size_t b_, size_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if(a_ < b_) {
        return false;
    }
    *out_result_ = a_ - b_;
    return true;
}

/** @brief size_tの乗算を行う。表現範囲外の場合はfalseを返す。 */
static inline bool size_mul_checked(size_t a_, size_t b_, size_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if(0 != b_ && (SIZE_MAX / b_) < a_) {
        return false;
    }
    *out_result_ = a_ * b_;
    return true;
}

/** @brief uint16_tの加算を行う。表現範囲外の場合はfalseを返す。 */
static inline bool u16_add_checked(uint16_t a_, uint16_t b_, uint16_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if((UINT16_MAX - b_) < a_) {
        return false;
    }
    *out_result_ = (uint16_t)(a_ + b_);
    return true;
}

/** @brief uint16_tの減算を行う。結果が負になる場合はfalseを返す。 */
static inline bool u16_sub_checked(uint16_t a_, uint16_t b_, uint16_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if(a_ < b_) {
        return false;
    }
    *out_result_ = (uint16_t)(a_ - b_);
    return true;
}

/** @brief int32_tの加算を行う。表現範囲外の場合はfalseを返す。 */
static inline bool i32_add_checked(int32_t a_, int32_t b_, int32_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if((0 < b_ && (INT32_MAX - b_) < a_) ||
       (0 > b_ && (INT32_MIN - b_) > a_)) {
        return false;
    }
    *out_result_ = a_ + b_;
    return true;
}

/** @brief int32_tの減算を行う。表現範囲外の場合はfalseを返す。 */
static inline bool i32_sub_checked(int32_t a_, int32_t b_, int32_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if((0 < b_ && (INT32_MIN + b_) > a_) ||
       (0 > b_ && (INT32_MAX + b_) < a_)) {
        return false;
    }
    *out_result_ = a_ - b_;
    return true;
}

/** @brief int32_tの乗算を行う。表現範囲外の場合はfalseを返す。 */
static inline bool i32_mul_checked(int32_t a_, int32_t b_, int32_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    // int32_t同士の積はint64_tで表現可能。乗算後に出力型の範囲を検査する。
    const int64_t result = (int64_t)a_ * (int64_t)b_;
    if(INT32_MIN > result || INT32_MAX < result) {
        return false;
    }
    *out_result_ = (int32_t)result;
    return true;
}

/**
 * @brief uintptr_tの加算を行う。表現範囲外の場合はfalseを返す。
 * @note 整数としての演算のみを保証する。PointerやAllocationのValidityは保証しない。
 */
static inline bool uintptr_add_checked(uintptr_t a_, uintptr_t b_, uintptr_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if((UINTPTR_MAX - b_) < a_) {
        return false;
    }
    *out_result_ = a_ + b_;
    return true;
}

/**
 * @brief uintptr_tの減算を行う。結果が負になる場合はfalseを返す。
 * @note 整数としての演算のみを保証する。PointerやAllocationのValidityは保証しない。
 */
static inline bool uintptr_sub_checked(uintptr_t a_, uintptr_t b_, uintptr_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if(a_ < b_) {
        return false;
    }
    *out_result_ = a_ - b_;
    return true;
}

// ============================================================
// Integer Predicate.
// ============================================================

/**
 * @brief value_が2の冪乗であるかを判定する。
 * @return 1を含む正の2の冪乗の場合はtrue。0を含むその他の値の場合はfalse。
 */
static inline bool size_powerof2(size_t value_) {
    return 0 != value_ && 0 == (value_ & (value_ - 1));
}

// ============================================================
// Rounding.
// ============================================================

/**
 * @brief value_以上の最小のalignment_の倍数を求める。
 * @param[in] value_ 切り上げ対象値。0を許容する。
 * @param[in] alignment_ 任意の正整数。
 * @return 切り上げ後の値。
 * @pre alignment_ > 0
 * @pre value_ <= SIZE_MAX - (SIZE_MAX % alignment_)
 * @note 本APIは事前条件の検証を行わない。事前条件の成立は呼び出し元の責務とする。
 */
static inline size_t size_roundup(size_t value_, size_t alignment_) {
    const size_t remainder = value_ % alignment_;
    const size_t padding = 0 == remainder ? 0 : alignment_ - remainder;
    return value_ + padding;
}

/**
 * @brief value_以上の最小のalignment_の倍数を求める（2の冪乗専用）。
 * @param[in] value_ 切り上げ対象値。0を許容する。
 * @param[in] alignment_ 0以外の2の冪乗。
 * @return 切り上げ後の値。
 * @pre alignment_は0以外の2の冪乗であること。
 * @pre value_ <= SIZE_MAX - (alignment_ - 1)
 * @note 本APIは事前条件の検証を行わない。事前条件の成立は呼び出し元の責務とする。
 */
static inline size_t size_roundup2(size_t value_, size_t alignment_) {
    const size_t mask = alignment_ - 1;
    return (value_ + mask) & (size_t)~mask;
}

/**
 * @brief value_以下の最大のalignment_の倍数を求める。
 * @param[in] value_ 切り下げ対象値。0を許容する。
 * @param[in] alignment_ 任意の正整数。
 * @return 切り下げ後の値。
 * @pre alignment_ > 0
 * @note 本APIは事前条件の検証を行わない。事前条件の成立は呼び出し元の責務とする。
 * @note 事前条件が成立していれば、演算結果は常にsize_tの表現範囲内に収まる。
 */
static inline size_t size_rounddown(size_t value_, size_t alignment_) {
    return value_ - value_ % alignment_;
}

/**
 * @brief value_以下の最大のalignment_の倍数を求める（2の冪乗専用）。
 * @param[in] value_ 切り下げ対象値。0を許容する。
 * @param[in] alignment_ 0以外の2の冪乗。
 * @return 切り下げ後の値。
 * @pre alignment_は0以外の2の冪乗であること。
 * @note 本APIは事前条件の検証を行わない。事前条件の成立は呼び出し元の責務とする。
 * @note 事前条件が成立していれば、演算結果は常にsize_tの表現範囲内に収まる。
 */
static inline size_t size_rounddown2(size_t value_, size_t alignment_) {
    return value_ & (size_t)~(alignment_ - 1);
}

/**
 * @brief value_をdivisor_で除算した商を整数へ切り上げる。
 * @param[in] value_ 被除数。0を許容する。
 * @param[in] divisor_ 任意の正整数。
 * @return 切り上げ後の商。
 * @pre divisor_ > 0
 * @note 本APIは事前条件の検証を行わない。事前条件の成立は呼び出し元の責務とする。
 * @note 事前条件が成立していれば、演算結果は常にsize_tの表現範囲内に収まる。
 */
static inline size_t size_howmany(size_t value_, size_t divisor_) {
    // 端数がある場合は商がSIZE_MAX未満であるため、1の加算は表現範囲内に収まる。
    return value_ / divisor_ + (0 != value_ % divisor_ ? 1 : 0);
}

/**
 * @brief value_をdivisor_で除算した商を整数へ切り上げる。
 * @param[in] value_ 被除数。0を許容する。
 * @param[in] divisor_ 任意の正整数。
 * @return 切り上げ後の商。
 * @pre value_ >= 0
 * @pre divisor_ > 0
 * @note 本APIは事前条件の検証を行わない。事前条件の成立は呼び出し元の責務とする。
 * @note 事前条件が成立していれば、演算結果は常にint32_tの表現範囲内に収まる。
 */
static inline int32_t i32_howmany(int32_t value_, int32_t divisor_) {
    // 端数がある場合は商がINT32_MAX未満であるため、1の加算は表現範囲内に収まる。
    return value_ / divisor_ + (0 != value_ % divisor_ ? 1 : 0);
}

// ============================================================
// Alignment Predicate.
// ============================================================

/**
 * @brief value_が任意の正整数alignment_の倍数であるかを判定する。
 * @return alignment_が正整数で、value_がその倍数の場合はtrue。それ以外はfalse。
 */
static inline bool size_is_aligned(size_t value_, size_t alignment_) {
    return 0 != alignment_ && 0 == value_ % alignment_;
}

/**
 * @brief value_が2の冪乗alignment_の倍数であるかを判定する。
 * @return alignment_が0以外の2の冪乗で、value_がその倍数の場合はtrue。それ以外はfalse。
 */
static inline bool size_is_aligned2(size_t value_, size_t alignment_) {
    return size_powerof2(alignment_) && 0 == (value_ & (alignment_ - 1));
}

/**
 * @brief uintptr_tのvalue_が2の冪乗alignment_の倍数であるかを判定する。
 * @return alignment_が0以外の2の冪乗で、value_がその倍数の場合はtrue。それ以外はfalse。
 * @note PointerやAllocationのValidityは保証しない。
 */
static inline bool uintptr_is_aligned2(uintptr_t value_, size_t alignment_) {
    // size_tとuintptr_tの表現範囲が異なる環境でも両方の値を保持して比較する。
    return size_powerof2(alignment_) && 0 == ((uintmax_t)value_ & (uintmax_t)(alignment_ - 1));
}

// ============================================================
// Checked Conversion.
// ============================================================

/** @brief size_tからuint16_tへ変換する。表現範囲外の場合はfalseを返す。 */
static inline bool size_to_u16_checked(size_t value_, uint16_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if(UINT16_MAX < value_) {
        return false;
    }
    *out_result_ = (uint16_t)value_;
    return true;
}

/** @brief size_tからint32_tへ変換する。表現範囲外の場合はfalseを返す。 */
static inline bool size_to_i32_checked(size_t value_, int32_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if((uintmax_t)INT32_MAX < (uintmax_t)value_) {
        return false;
    }
    *out_result_ = (int32_t)value_;
    return true;
}

/** @brief int64_tからint32_tへ変換する。表現範囲外の場合はfalseを返す。 */
static inline bool i64_to_i32_checked(int64_t value_, int32_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }
    if(INT32_MIN > value_ || INT32_MAX < value_) {
        return false;
    }
    *out_result_ = (int32_t)value_;
    return true;
}

/** @brief size_tからuintptr_tへ変換する。表現範囲外の場合はfalseを返す。 */
static inline bool size_to_uintptr_checked(size_t value_, uintptr_t* out_result_) {
    if(NULL == out_result_) {
        return false;
    }

#if SIZE_MAX > UINTPTR_MAX
    if(value_ > (size_t)UINTPTR_MAX) {
        return false;
    }
#endif

    *out_result_ = (uintptr_t)value_;
    return true;
}

#ifdef __cplusplus
}
#endif
#endif
