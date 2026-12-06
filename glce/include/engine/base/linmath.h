// SPDX-License-Identifier: MIT
// Copyright (c) 2025 chocolate-pie24

 /** @ingroup base
 *
 * @file linmath.h
 * @brief ベクトルおよび行列の基本演算を行うAPI
 *
 * @details
 * 4行4列の行列は行優先で格納し、列ベクトルに左から乗算する。
 * 回転行列は右手系に従い、回転角はラジアン単位で指定する。
 * 非NULLのPointer引数は、該当する型のObjectを指すこと。
 * 入力先のObjectは読み取り可能、出力先のObjectは書き込み可能であること。
 */
#ifndef GLCE_ENGINE_BASE_LINMATH_H
#define GLCE_ENGINE_BASE_LINMATH_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

// ============================================================
// Type Definitions.
// ============================================================
/**
 * @brief int16_t型2次元ベクトル定義
 *
 */
typedef struct vec2i16 {
    int16_t elem[2];
} vec2i16_t;

/**
 * @brief uint16_t型2次元ベクトル定義
 *
 */
typedef struct vec2u16 {
    uint16_t elem[2];
} vec2u16_t;

/**
 * @brief float型2次元ベクトル定義
 *
 */
typedef struct vec2f {
    float elem[2];  /**< ベクトル要素格納配列 */
} vec2f_t;

/**
 * @brief float型3次元ベクトル定義
 *
 */
typedef struct vec3f {
    float elem[3];  /**< ベクトル要素格納配列 */
} vec3f_t;

/**
 * @brief float型4次元ベクトル定義
 *
 */
typedef struct vec4f {
    float elem[4];  /**< ベクトル要素格納配列 */
} vec4f_t;

/**
 * @brief uint8_t型4次元ベクトル定義
 *
 */
typedef struct vec4u8 {
    uint8_t elem[4];    /**< ベクトル要素格納配列 */
} vec4u8_t;

/**
 * @brief int8_t型4次元ベクトル定義
 *
 */
typedef struct vec4i8 {
    int8_t elem[4]; /**< ベクトル要素格納配列 */
} vec4i8_t;

/**
 * @brief float型4x4行列定義
 * @warning 配列要素は行優先で格納すること
 *
 */
typedef struct mat4x4f {
    float elem[16]; /**< 4x4行列要素格納配列 */
} mat4x4f_t;

// ============================================================
// Vector Operations.
// ============================================================
/**
 * @brief int16_t型2次元ベクトルを初期化する。
 * @param[in] x_ X成分。
 * @param[in] y_ Y成分。
 * @return 初期化したベクトル。
 */
vec2i16_t vec2i16_initialize(int16_t x_, int16_t y_);

/**
 * @brief 全成分が0の2次元ベクトルを返す。
 * @return ゼロベクトル。
 */
vec2i16_t vec2i16_zero(void);

/**
 * @brief int16_t型2次元ベクトルを成分ごとに加算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 加算結果。
 * @pre 各成分の和がint16_tの表現範囲内に収まること。
 * @note APIは表現範囲を検査しない。
 */
vec2i16_t vec2i16_add(vec2i16_t a_, vec2i16_t b_);

/**
 * @brief 成分ごとに減算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @pre 各成分の演算結果がint16_tの表現範囲内に収まること。
 * @note APIは表現範囲を検査しない。
 */
vec2i16_t vec2i16_sub(vec2i16_t a_, vec2i16_t b_);

/**
 * @brief ベクトルのスカラー倍を計算する。
 * @param[in] vec_ 演算対象のベクトル。
 * @param[in] scale_ スカラー値。
 * @return 演算結果。
 * @pre 各成分の演算結果がint16_tの表現範囲内に収まること。
 * @note APIは表現範囲を検査しない。
 */
vec2i16_t vec2i16_scale(vec2i16_t vec_, int16_t scale_);

/**
 * @brief 成分ごとの最小値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec2i16_t vec2i16_component_min(vec2i16_t a_, vec2i16_t b_);

/**
 * @brief 成分ごとの最大値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec2i16_t vec2i16_component_max(vec2i16_t a_, vec2i16_t b_);

/**
 * @brief 全成分の完全一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 全成分が一致する場合はtrue、それ以外はfalse。
 */
bool vec2i16_is_equal(vec2i16_t a_, vec2i16_t b_);

/**
 * @brief uint16_t型2次元ベクトルを初期化する。
 * @param[in] x_ X成分。
 * @param[in] y_ Y成分。
 * @return 初期化したベクトル。
 */
vec2u16_t vec2u16_initialize(uint16_t x_, uint16_t y_);

/**
 * @brief 全成分が0のベクトルを返す。
 * @return ゼロベクトル。
 */
vec2u16_t vec2u16_zero(void);

/**
 * @brief uint16_t型2次元ベクトルを成分ごとに加算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 各成分の和をuint16_tへ変換したベクトル。
 * @note 表現範囲を超える成分はuint16_tの範囲で折り返す。表現範囲の検査は行わない。
 */
vec2u16_t vec2u16_add(vec2u16_t a_, vec2u16_t b_);

/**
 * @brief 成分ごとに減算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @note 表現範囲を超える成分は型の範囲で折り返す。表現範囲の検査は行わない。
 */
vec2u16_t vec2u16_sub(vec2u16_t a_, vec2u16_t b_);

/**
 * @brief ベクトルのスカラー倍を計算する。
 * @param[in] vec_ 演算対象のベクトル。
 * @param[in] scale_ スカラー値。
 * @return 演算結果。
 * @note 表現範囲を超える成分は型の範囲で折り返す。表現範囲の検査は行わない。
 */
vec2u16_t vec2u16_scale(vec2u16_t vec_, uint16_t scale_);

/**
 * @brief 成分ごとの最小値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec2u16_t vec2u16_component_min(vec2u16_t a_, vec2u16_t b_);

/**
 * @brief 成分ごとの最大値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec2u16_t vec2u16_component_max(vec2u16_t a_, vec2u16_t b_);

/**
 * @brief 全成分の完全一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 全成分が一致する場合はtrue、それ以外はfalse。
 */
bool vec2u16_is_equal(vec2u16_t a_, vec2u16_t b_);

/**
 * @brief 2次元ベクトルxyを初期化する
 *
 * @param[in] x_ 初期化値(x)
 * @param[in] y_ 初期化値(y)
 *
 * @return 初期化されたvec2f_t構造体インスタンス
 */
vec2f_t vec2f_initialize(float x_, float y_);

/**
 * @brief 全成分が0のベクトルを返す。
 * @return ゼロベクトル。
 */
vec2f_t vec2f_zero(void);

/**
 * @brief 2次元ベクトルの足し算vec1_ + vec2_を実行し、返り値として返す
 *
 * @param[in] vec1_ vec2f_t構造体インスタンス
 * @param[in] vec2_ vec2f_t構造体インスタンス
 *
 * @return 加算結果vec2f_t構造体インスタンス
 */
vec2f_t vec2f_add(vec2f_t vec1_, vec2f_t vec2_);

/**
 * @brief 成分ごとに減算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec2f_t vec2f_sub(vec2f_t a_, vec2f_t b_);

/**
 * @brief ベクトルのスカラー倍を計算する。
 * @param[in] vec_ 演算対象のベクトル。
 * @param[in] scale_ スカラー値。
 * @return 演算結果。
 */
vec2f_t vec2f_scale(vec2f_t vec_, float scale_);

/**
 * @brief 成分ごとの最小値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @note NaNを含む場合の最小値・最大値は保証しない。
 */
vec2f_t vec2f_component_min(vec2f_t a_, vec2f_t b_);

/**
 * @brief 成分ごとの最大値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @note NaNを含む場合の最小値・最大値は保証しない。
 */
vec2f_t vec2f_component_max(vec2f_t a_, vec2f_t b_);

/**
 * @brief 全成分の完全一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 全成分が一致する場合はtrue、それ以外はfalse。
 * @note floatの==による比較を行う。NaNは一致しない。+0と-0は一致する。
 */
bool vec2f_is_equal(vec2f_t a_, vec2f_t b_);

/**
 * @brief 内積を計算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 内積。
 */
float vec2f_dot(vec2f_t a_, vec2f_t b_);

/**
 * @brief ベクトルの長さの2乗を返す。
 * @param[in] vec_ 演算対象のベクトル。
 * @return 長さの2乗。
 */
float vec2f_length_squared(vec2f_t vec_);

/**
 * @brief ベクトルの長さを返す。
 * @param[in] vec_ 演算対象のベクトル。
 * @return ベクトルの長さ。
 */
float vec2f_length(vec2f_t vec_);

/**
 * @brief ベクトルを正規化する。
 * @param[in] vec_ 演算対象のベクトル。
 * @return 正規化結果。長さが0に近い場合はゼロベクトル。
 * @note 入力成分や演算結果の有限性は検査しない。
 */
vec2f_t vec2f_normalize(vec2f_t vec_);

/**
 * @brief ベクトルの長さが1に近いか判定する。
 * @param[in] vec_ 演算対象のベクトル。
 * @return 長さと1の絶対差が比較閾値以下ならtrue、それ以外はfalse。
 */
bool vec2f_is_normalized(vec2f_t vec_);

/**
 * @brief 2次元ベクトルの全成分が有限値であるか判定する。
 * @param[in] vec_ 判定対象のベクトル。
 * @return 全成分が有限値ならtrue、NaN / Infを含む場合はfalse。
 */
bool vec2f_is_finite(vec2f_t vec_);

/**
 * @brief 全成分の近似一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @param[in] tolerance_ 許容絶対誤差。
 * @return 全成分の絶対差がtolerance_以下の場合はtrue、それ以外はfalse。
 * @pre tolerance_は有限かつ0以上であること。
 * @note NaNまたはInfを含む場合はfalse。
 */
bool vec2f_is_nearly_equal(vec2f_t a_, vec2f_t b_, float tolerance_);

/**
 * @brief 3次元ベクトルxyzを初期化する
 *
 * @param[in] x_ 初期化値(x)
 * @param[in] y_ 初期化値(y)
 * @param[in] z_ 初期化値(z)
 *
 * @return 初期化されたvec3f_t構造体インスタンス
 */
vec3f_t vec3f_initialize(float x_, float y_, float z_);

/**
 * @brief 全成分が0のベクトルを返す。
 * @return ゼロベクトル。
 */
vec3f_t vec3f_zero(void);

/**
 * @brief 3次元ベクトルの足し算vec1_ + vec2_を実行し、返り値として返す
 *
 * @param[in] vec1_ vec3f_t構造体インスタンス
 * @param[in] vec2_ vec3f_t構造体インスタンス
 *
 * @return 加算結果のvec3f_t構造体インスタンス
 */
vec3f_t vec3f_add(vec3f_t vec1_, vec3f_t vec2_);

/**
 * @brief 3次元ベクトルの足し算vec1_ - vec2_を実行し、返り値として返す
 *
 * @param[in] vec1_ vec3f_t構造体インスタンス
 * @param[in] vec2_ vec3f_t構造体インスタンス
 *
 * @return 減算結果のvec3f_t構造体インスタンス
 */
vec3f_t vec3f_sub(vec3f_t vec1_, vec3f_t vec2_);

/**
 * @brief 3次元ベクトルのスカラー倍を計算する
 *
 * @param[in] vec_ vec3f_t構造体インスタンス
 * @param[in] scale_ 掛ける値
 *
 * @return 計算結果vec3f_t構造体インスタンス
 */
vec3f_t vec3f_scale(vec3f_t vec_, float scale_);

/**
 * @brief v1_とv2_の各要素の小さい方を格納したvec3f_tを返す
 *
 * @param[in] v1_ vec3f_t構造体インスタンス1
 * @param[in] v2_ vec3f_t構造体インスタンス2
 *
 * @return vec3f_t v1_, v2_の各要素の小さい方を格納したvec3f_t
 */
vec3f_t vec3f_component_min(vec3f_t v1_, vec3f_t v2_);

/**
 * @brief v1_とv2_の各要素の大きい方を格納したvec3f_tを返す
 *
 * @param[in] v1_ vec3f_t構造体インスタンス1
 * @param[in] v2_ vec3f_t構造体インスタンス2
 *
 * @return vec3f_t v1_, v2_の各要素の大きい方を格納したvec3f_t
 */
vec3f_t vec3f_component_max(vec3f_t v1_, vec3f_t v2_);

/**
 * @brief 全成分の完全一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 全成分が一致する場合はtrue、それ以外はfalse。
 * @note floatの==による比較を行う。NaNは一致しない。+0と-0は一致する。
 */
bool vec3f_is_equal(vec3f_t a_, vec3f_t b_);

/**
 * @brief 内積を計算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 内積。
 */
float vec3f_dot(vec3f_t a_, vec3f_t b_);

/**
 * @brief 3次元ベクトルの長さの2乗を返す
 *
 * @param[in] vec_ 計算対象ベクトル
 *
 * @return float 長さの2乗値
 */
float vec3f_length_squared(vec3f_t vec_);

/**
 * @brief 3次元ベクトルの長さを返す
 *
 * @param[in] vec_ 計算対象ベクトル
 *
 * @return float 計算されたベクトルの長さ
 */
float vec3f_length(vec3f_t vec_);

/**
 * @brief 3次元ベクトルを正規化する。
 * @param[in] vec_ 正規化対象のベクトル。
 * @return 正規化結果。長さが0に近い場合はzeroベクトルを返す。
 * @note 入力成分や演算結果の有限性は検査しない。
 */
vec3f_t vec3f_normalize(vec3f_t vec_);

/**
 * @brief 3次元ベクトルの長さが1に近いか判定する。
 * @param[in] vec_ 判定対象のベクトル。
 * @return 長さと1の絶対差が比較閾値以下ならtrue、それ以外はfalse。
 */
bool vec3f_is_normalized(vec3f_t vec_);

/**
 * @brief 3次元ベクトルの全要素が有限の値かをチェックする
 *
 * @param[in] vec_ 判定対象vec3f_t構造体インスタンス
 *
 * @return true 全要素が正常
 * @return false 要素にNaN, Infが含まれる
 */
bool vec3f_is_finite(vec3f_t vec_);

/**
 * @brief 全成分の近似一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @param[in] tolerance_ 許容絶対誤差。
 * @return 全成分の絶対差がtolerance_以下の場合はtrue、それ以外はfalse。
 * @pre tolerance_は有限かつ0以上であること。
 * @note NaNまたはInfを含む場合はfalse。
 */
bool vec3f_is_nearly_equal(vec3f_t a_, vec3f_t b_, float tolerance_);

/**
 * @brief 3次元ベクトルの外積を計算する
 *
 * @details
 * vec1_ × vec2_を計算する。
 * 結果の方向は右手系に従う。
 *
 * @pre 入力ベクトルの全成分が有限値であること。
 * @note APIは事前条件を検査しない。
 *
 * @param[in] vec1_ 外積の左側のベクトル
 * @param[in] vec2_ 外積の右側のベクトル
 *
 * @return 外積の計算結果
 */
vec3f_t vec3f_cross(vec3f_t vec1_, vec3f_t vec2_);

/**
 * @brief 4次元ベクトルxyzwを初期化する
 *
 * @param[in] x_ 初期化値(x)
 * @param[in] y_ 初期化値(y)
 * @param[in] z_ 初期化値(z)
 * @param[in] w_ 初期化値(w)
 *
 * @return 初期化されたvec4f_t構造体インスタンス
 */
vec4f_t vec4f_initialize(float x_, float y_, float z_, float w_);

/**
 * @brief 全成分が0のベクトルを返す。
 * @return ゼロベクトル。
 */
vec4f_t vec4f_zero(void);

/**
 * @brief 4次元ベクトルの足し算vec1_ + vec2_を実行し、返り値として返す
 *
 * @param[in] vec1_ vec4f_t構造体インスタンス
 * @param[in] vec2_ vec4f_t構造体インスタンス
 *
 * @return 加算されたvec4f_t構造体インスタンス
 */
vec4f_t vec4f_add(vec4f_t vec1_, vec4f_t vec2_);

/**
 * @brief 成分ごとに減算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec4f_t vec4f_sub(vec4f_t a_, vec4f_t b_);

/**
 * @brief ベクトルのスカラー倍を計算する。
 * @param[in] vec_ 演算対象のベクトル。
 * @param[in] scale_ スカラー値。
 * @return 演算結果。
 */
vec4f_t vec4f_scale(vec4f_t vec_, float scale_);

/**
 * @brief 成分ごとの最小値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @note NaNを含む場合の最小値・最大値は保証しない。
 */
vec4f_t vec4f_component_min(vec4f_t a_, vec4f_t b_);

/**
 * @brief 成分ごとの最大値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @note NaNを含む場合の最小値・最大値は保証しない。
 */
vec4f_t vec4f_component_max(vec4f_t a_, vec4f_t b_);

/**
 * @brief 全成分の完全一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 全成分が一致する場合はtrue、それ以外はfalse。
 * @note floatの==による比較を行う。NaNは一致しない。+0と-0は一致する。
 */
bool vec4f_is_equal(vec4f_t a_, vec4f_t b_);

/**
 * @brief 内積を計算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 内積。
 */
float vec4f_dot(vec4f_t a_, vec4f_t b_);

/**
 * @brief ベクトルの長さの2乗を返す。
 * @param[in] vec_ 演算対象のベクトル。
 * @return 長さの2乗。
 */
float vec4f_length_squared(vec4f_t vec_);

/**
 * @brief ベクトルの長さを返す。
 * @param[in] vec_ 演算対象のベクトル。
 * @return ベクトルの長さ。
 */
float vec4f_length(vec4f_t vec_);

/**
 * @brief ベクトルを正規化する。
 * @param[in] vec_ 演算対象のベクトル。
 * @return 正規化結果。長さが0に近い場合はゼロベクトル。
 * @note 入力成分や演算結果の有限性は検査しない。
 */
vec4f_t vec4f_normalize(vec4f_t vec_);

/**
 * @brief ベクトルの長さが1に近いか判定する。
 * @param[in] vec_ 演算対象のベクトル。
 * @return 長さと1の絶対差が比較閾値以下ならtrue、それ以外はfalse。
 */
bool vec4f_is_normalized(vec4f_t vec_);

/**
 * @brief 全成分が有限値であるか判定する。
 * @param[in] vec_ 演算対象のベクトル。
 * @return 全成分が有限値ならtrue、NaN / Infを含む場合はfalse。
 */
bool vec4f_is_finite(vec4f_t vec_);

/**
 * @brief 全成分の近似一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @param[in] tolerance_ 許容絶対誤差。
 * @return 全成分の絶対差がtolerance_以下の場合はtrue、それ以外はfalse。
 * @pre tolerance_は有限かつ0以上であること。
 * @note NaNまたはInfを含む場合はfalse。
 */
bool vec4f_is_nearly_equal(vec4f_t a_, vec4f_t b_, float tolerance_);

/**
 * @brief 4次元ベクトルrgbaを初期化する
 *
 * @param[in] r_ 初期化値(r)
 * @param[in] g_ 初期化値(g)
 * @param[in] b_ 初期化値(b)
 * @param[in] a_ 初期化値(a)
 *
 * @return 初期化されたvec4u8_t構造体インスタンス
 */
vec4u8_t vec4u8_initialize(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_);

/**
 * @brief 全成分が0のベクトルを返す。
 * @return ゼロベクトル。
 */
vec4u8_t vec4u8_zero(void);

/**
 * @brief 成分ごとに加算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @note 表現範囲を超える成分は型の範囲で折り返す。表現範囲の検査は行わない。
 */
vec4u8_t vec4u8_add(vec4u8_t a_, vec4u8_t b_);

/**
 * @brief 成分ごとに減算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @note 表現範囲を超える成分は型の範囲で折り返す。表現範囲の検査は行わない。
 */
vec4u8_t vec4u8_sub(vec4u8_t a_, vec4u8_t b_);

/**
 * @brief ベクトルのスカラー倍を計算する。
 * @param[in] vec_ 演算対象のベクトル。
 * @param[in] scale_ スカラー値。
 * @return 演算結果。
 * @note 表現範囲を超える成分は型の範囲で折り返す。表現範囲の検査は行わない。
 */
vec4u8_t vec4u8_scale(vec4u8_t vec_, uint8_t scale_);

/**
 * @brief 成分ごとの最小値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec4u8_t vec4u8_component_min(vec4u8_t a_, vec4u8_t b_);

/**
 * @brief 成分ごとの最大値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec4u8_t vec4u8_component_max(vec4u8_t a_, vec4u8_t b_);

/**
 * @brief 全成分の完全一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 全成分が一致する場合はtrue、それ以外はfalse。
 */
bool vec4u8_is_equal(vec4u8_t a_, vec4u8_t b_);

/**
 * @brief 4次元ベクトルxyzwを初期化する
 *
 * @param[in] x_ 初期化値(x)
 * @param[in] y_ 初期化値(y)
 * @param[in] z_ 初期化値(z)
 * @param[in] w_ 初期化値(w)
 *
 * @return 初期化されたvec4i8_t構造体インスタンス
 */
vec4i8_t vec4i8_initialize(int8_t x_, int8_t y_, int8_t z_, int8_t w_);

/**
 * @brief 全成分が0のベクトルを返す。
 * @return ゼロベクトル。
 */
vec4i8_t vec4i8_zero(void);

/**
 * @brief 成分ごとに加算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @pre 各成分の演算結果がint8_tの表現範囲内に収まること。
 * @note APIは表現範囲を検査しない。
 */
vec4i8_t vec4i8_add(vec4i8_t a_, vec4i8_t b_);

/**
 * @brief 成分ごとに減算する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 * @pre 各成分の演算結果がint8_tの表現範囲内に収まること。
 * @note APIは表現範囲を検査しない。
 */
vec4i8_t vec4i8_sub(vec4i8_t a_, vec4i8_t b_);

/**
 * @brief ベクトルのスカラー倍を計算する。
 * @param[in] vec_ 演算対象のベクトル。
 * @param[in] scale_ スカラー値。
 * @return 演算結果。
 * @pre 各成分の演算結果がint8_tの表現範囲内に収まること。
 * @note APIは表現範囲を検査しない。
 */
vec4i8_t vec4i8_scale(vec4i8_t vec_, int8_t scale_);

/**
 * @brief 成分ごとの最小値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec4i8_t vec4i8_component_min(vec4i8_t a_, vec4i8_t b_);

/**
 * @brief 成分ごとの最大値を返す。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 演算結果。
 */
vec4i8_t vec4i8_component_max(vec4i8_t a_, vec4i8_t b_);

/**
 * @brief 全成分の完全一致を判定する。
 * @param[in] a_ 第1ベクトル。
 * @param[in] b_ 第2ベクトル。
 * @return 全成分が一致する場合はtrue、それ以外はfalse。
 */
bool vec4i8_is_equal(vec4i8_t a_, vec4i8_t b_);

// ============================================================
// Matrix Operations.
// ============================================================
/**
 * @brief 4行4列の行列の全要素を0にする
 *
 * @note out_mat_ == NULLの場合は何もしない
 *
 * @param[out] out_mat_ 要素を0にする行列
 */
void mat4f_zero(mat4x4f_t* out_mat_);

/**
 * @brief 4行4列の行列を単位行列にする
 *
 * @note out_mat_ == NULLの場合は何もしない
 *
 * @param[out] out_mat_ 単位行列にする行列
 */
void mat4f_identity(mat4x4f_t* out_mat_);

/**
 * @brief 行列の積 mat1_ × mat2_ を計算する。
 * @param[in] mat1_ 左側の行列。
 * @param[in] mat2_ 右側の行列。
 * @param[out] out_mat_ 積の出力先。
 * @note いずれかのPointerがNULLの場合は出力先を変更しない。
 * @note out_mat_はmat1_またはmat2_と同一Objectを指してもよい。
 */
void mat4f_mul(const mat4x4f_t* mat1_, const mat4x4f_t* mat2_, mat4x4f_t* out_mat_);

/**
 * @brief 4行4列の行列を転置する
 *
 * @note mat_ == NULLの場合は何もしない
 *
 * @param[in,out] mat_ 転置行列化する行列
 */
void mat4f_transpose(mat4x4f_t* mat_);

/**
 * @brief 4行4列の行列をコピーする
 *
 * @note 以下の場合は何もしない
 * - src_ == NULL
 * - dst_ == NULL
 *
 * @param[in] src_ コピー元行列
 * @param[out] dst_ コピー先行列
 */
void mat4f_copy(const mat4x4f_t* src_, mat4x4f_t* dst_);

/**
 * @brief 4行4列の行列を逆行列に変換する。
 * @param[in,out] mat_ 変換対象の行列。
 * @retval true 逆行列の計算を実行した。
 * @retval false mat_がNULL、または行列式の絶対値が判定閾値以下。行列は変更しない。
 * @note 入力成分、行列式および結果の有限性は検査しない。
 */
bool mat4f_inverse(mat4x4f_t* mat_);

/**
 * @brief mat_ x vec_を計算し、結果を返す
 *
 * @note 行列の要素は全て行優先で格納されていること
 *
 * @note mat_ == NULLの場合は0ベクトルを返す。
 *
 * @param[in] mat_ 4行4列の行列
 * @param[in] vec_ 4次元ベクトル
 *
 * @return 計算されたvec4f_t構造体インスタンス
 */
vec4f_t mat4f_vec4f_mul(const mat4x4f_t* mat_, vec4f_t vec_);

/**
 * @brief 平行移動行列を生成する。
 * @param[in] position_ 平行移動量。
 * @param[out] mat_ 行列の出力先。
 * @note mat_がNULLの場合は何もしない。
 */
void mat4f_translation(vec3f_t position_, mat4x4f_t* mat_);

/**
 * @brief X軸周りの回転行列を生成する。
 * @param[in] radian_ X軸周りの回転角（radian）。
 * @param[out] mat_ 行列の出力先。
 * @note mat_がNULLの場合は何もしない。
 */
void mat4f_rot_x(float radian_, mat4x4f_t* mat_);

/**
 * @brief Y軸周りの回転行列を生成する。
 * @param[in] radian_ Y軸周りの回転角（radian）。
 * @param[out] mat_ 行列の出力先。
 * @note mat_がNULLの場合は何もしない。
 */
void mat4f_rot_y(float radian_, mat4x4f_t* mat_);

/**
 * @brief Z軸周りの回転行列を生成する。
 * @param[in] radian_ Z軸周りの回転角（radian）。
 * @param[out] mat_ 行列の出力先。
 * @note mat_がNULLの場合は何もしない。
 */
void mat4f_rot_z(float radian_, mat4x4f_t* mat_);

/**
 * @brief X、Y、Z軸の回転行列を合成する。
 * @param[in] x_radian_ X軸周りの回転角（radian）。
 * @param[in] y_radian_ Y軸周りの回転角（radian）。
 * @param[in] z_radian_ Z軸周りの回転角（radian）。
 * @param[out] mat_ 合成行列の出力先。
 * @note 合成行列は Rx × Ry × Rz。列ベクトルに適用する場合、固定軸周りの回転はZ、Y、Xの順に作用する。
 * @note mat_がNULLの場合は何もしない。
 */
void mat4f_rot_xyz(float x_radian_, float y_radian_, float z_radian_, mat4x4f_t* mat_);

/**
 * @brief 3次元座標にアフィン変換を適用する。
 *
 * @param[in] mat_ 変換行列。
 * @param[in] point_ 変換対象の3次元座標。
 *
 * @return 変換後の3次元座標。mat_ がNULLの場合はゼロベクトル。
 *
 * @note 同次座標のw成分を1として変換するため、平行移動の影響を受ける。
 * @note 透視除算は行わない。
 * @note 入力値および演算結果の有限性は検査しない。
 */
vec3f_t mat4f_transform_point(const mat4x4f_t* mat_, vec3f_t point_);

/**
 * @brief 3次元方向ベクトルにアフィン変換を適用する。
 *
 * @param[in] mat_ 変換行列。
 * @param[in] direction_ 変換対象の3次元方向ベクトル。
 *
 * @return 変換後の3次元方向ベクトル。mat_ がNULLの場合はゼロベクトル。
 *
 * @note 同次座標のw成分を0として変換するため、平行移動の影響を受けない。
 * @note 変換後の方向ベクトルの正規化は行わない。
 * @note 法線変換に必要となる逆転置行列の算出は行わない。
 * @note 入力値および演算結果の有限性は検査しない。
 */
vec3f_t mat4f_transform_direction(const mat4x4f_t* mat_, vec3f_t direction_);

/**
 * @brief 4x4行列の全要素が有限値であるか判定する。
 * @param[in] mat_ 判定対象の行列。
 * @return 全成分が有限値ならtrue、NaN / Infを含む場合はfalse。
 */
bool mat4f_is_finite(const mat4x4f_t* mat_);

#ifdef __cplusplus
}
#endif
#endif
