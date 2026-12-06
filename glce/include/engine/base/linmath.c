// SPDX-License-Identifier: MIT
// Copyright (c) 2025 chocolate-pie24

#include "engine/base/linmath.h"

#include <stddef.h>
#include <stdbool.h>
#include <math.h>

#include "engine/base/floatmath.h"
#include "engine/base/choco_math.h"

#define DET_EPS 1.0e-6f // 行列式ゼロ判定用閾値

vec2i16_t vec2i16_initialize(int16_t x_, int16_t y_) {
    vec2i16_t ret = { 0 };

    ret.elem[0] = x_;
    ret.elem[1] = y_;

    return ret;
}

vec2i16_t vec2i16_zero(void) {
    return (vec2i16_t){ 0 };
}

vec2i16_t vec2i16_add(vec2i16_t a_, vec2i16_t b_) {
    vec2i16_t ret = { 0 };

    ret.elem[0] = a_.elem[0] + b_.elem[0];
    ret.elem[1] = a_.elem[1] + b_.elem[1];

    return ret;
}

vec2i16_t vec2i16_sub(vec2i16_t a_, vec2i16_t b_) {
    vec2i16_t ret = { 0 };

    ret.elem[0] = (int16_t)((int32_t)a_.elem[0] - (int32_t)b_.elem[0]);
    ret.elem[1] = (int16_t)((int32_t)a_.elem[1] - (int32_t)b_.elem[1]);

    return ret;
}

vec2i16_t vec2i16_scale(vec2i16_t vec_, int16_t scale_) {
    vec2i16_t ret = { 0 };

    ret.elem[0] = (int16_t)((int32_t)vec_.elem[0] * (int32_t)scale_);
    ret.elem[1] = (int16_t)((int32_t)vec_.elem[1] * (int32_t)scale_);

    return ret;
}

vec2i16_t vec2i16_component_min(vec2i16_t a_, vec2i16_t b_) {
    vec2i16_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] > b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] > b_.elem[1]) ? b_.elem[1] : a_.elem[1];

    return ret;
}

vec2i16_t vec2i16_component_max(vec2i16_t a_, vec2i16_t b_) {
    vec2i16_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] < b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] < b_.elem[1]) ? b_.elem[1] : a_.elem[1];

    return ret;
}

bool vec2i16_is_equal(vec2i16_t a_, vec2i16_t b_) {
    return a_.elem[0] == b_.elem[0] &&
           a_.elem[1] == b_.elem[1];
}

vec2u16_t vec2u16_initialize(uint16_t x_, uint16_t y_) {
    vec2u16_t ret = { 0 };

    ret.elem[0] = x_;
    ret.elem[1] = y_;

    return ret;
}

vec2u16_t vec2u16_zero(void) {
    return (vec2u16_t){ 0 };
}

vec2u16_t vec2u16_add(vec2u16_t a_, vec2u16_t b_) {
    vec2u16_t ret = { 0 };

    ret.elem[0] = a_.elem[0] + b_.elem[0];
    ret.elem[1] = a_.elem[1] + b_.elem[1];

    return ret;
}

vec2u16_t vec2u16_sub(vec2u16_t a_, vec2u16_t b_) {
    vec2u16_t ret = { 0 };

    ret.elem[0] = (uint16_t)((uint32_t)a_.elem[0] - (uint32_t)b_.elem[0]);
    ret.elem[1] = (uint16_t)((uint32_t)a_.elem[1] - (uint32_t)b_.elem[1]);

    return ret;
}

vec2u16_t vec2u16_scale(vec2u16_t vec_, uint16_t scale_) {
    vec2u16_t ret = { 0 };

    ret.elem[0] = (uint16_t)((uint32_t)vec_.elem[0] * (uint32_t)scale_);
    ret.elem[1] = (uint16_t)((uint32_t)vec_.elem[1] * (uint32_t)scale_);

    return ret;
}

vec2u16_t vec2u16_component_min(vec2u16_t a_, vec2u16_t b_) {
    vec2u16_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] > b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] > b_.elem[1]) ? b_.elem[1] : a_.elem[1];

    return ret;
}

vec2u16_t vec2u16_component_max(vec2u16_t a_, vec2u16_t b_) {
    vec2u16_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] < b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] < b_.elem[1]) ? b_.elem[1] : a_.elem[1];

    return ret;
}

bool vec2u16_is_equal(vec2u16_t a_, vec2u16_t b_) {
    return a_.elem[0] == b_.elem[0] &&
           a_.elem[1] == b_.elem[1];
}

vec2f_t vec2f_initialize(float x_, float y_) {
    vec2f_t ret = { 0 };

    ret.elem[0] = x_;
    ret.elem[1] = y_;

    return ret;
}

vec2f_t vec2f_zero(void) {
    return (vec2f_t){ 0 };
}

vec2f_t vec2f_add(vec2f_t vec1_, vec2f_t vec2_) {
    vec2f_t ret = { 0 };

    ret.elem[0] = vec1_.elem[0] + vec2_.elem[0];
    ret.elem[1] = vec1_.elem[1] + vec2_.elem[1];

    return ret;
}

vec2f_t vec2f_sub(vec2f_t a_, vec2f_t b_) {
    vec2f_t ret = { 0 };

    ret.elem[0] = a_.elem[0] - b_.elem[0];
    ret.elem[1] = a_.elem[1] - b_.elem[1];

    return ret;
}

vec2f_t vec2f_scale(vec2f_t vec_, float scale_) {
    vec2f_t ret = { 0 };

    ret.elem[0] = vec_.elem[0] * scale_;
    ret.elem[1] = vec_.elem[1] * scale_;

    return ret;
}

vec2f_t vec2f_component_min(vec2f_t a_, vec2f_t b_) {
    vec2f_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] > b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] > b_.elem[1]) ? b_.elem[1] : a_.elem[1];

    return ret;
}

vec2f_t vec2f_component_max(vec2f_t a_, vec2f_t b_) {
    vec2f_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] < b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] < b_.elem[1]) ? b_.elem[1] : a_.elem[1];

    return ret;
}

bool vec2f_is_equal(vec2f_t a_, vec2f_t b_) {
    return a_.elem[0] == b_.elem[0] &&
           a_.elem[1] == b_.elem[1];
}

float vec2f_dot(vec2f_t a_, vec2f_t b_) {
    return (a_.elem[0] * b_.elem[0]) + (a_.elem[1] * b_.elem[1]);
}

float vec2f_length_squared(vec2f_t vec_) {
    return (vec_.elem[0] * vec_.elem[0]) + (vec_.elem[1] * vec_.elem[1]);
}

float vec2f_length(vec2f_t vec_) {
    return sqrtf(vec2f_length_squared(vec_));
}

vec2f_t vec2f_normalize(vec2f_t vec_) {
    vec2f_t ret = vec2f_zero();

    const float length = vec2f_length(vec_);
    if(float_is_nearly_equal(length, 0.0f, FLOAT_EQUAL_EPS)) {
        return ret;
    }

    ret.elem[0] = vec_.elem[0] / length;
    ret.elem[1] = vec_.elem[1] / length;

    return ret;
}

bool vec2f_is_normalized(vec2f_t vec_) {
    return float_is_nearly_equal(vec2f_length(vec_), 1.0f, FLOAT_EQUAL_EPS);
}

bool vec2f_is_finite(vec2f_t vec_) {
    if(!isfinite(vec_.elem[0]) || !isfinite(vec_.elem[1])) {
        return false;
    }
    return true;
}

bool vec2f_is_nearly_equal(vec2f_t a_, vec2f_t b_, float tolerance_) {
    return float_is_nearly_equal(a_.elem[0], b_.elem[0], tolerance_) &&
           float_is_nearly_equal(a_.elem[1], b_.elem[1], tolerance_);
}

vec3f_t vec3f_initialize(float x_, float y_, float z_) {
    vec3f_t ret = { 0 };

    ret.elem[0] = x_;
    ret.elem[1] = y_;
    ret.elem[2] = z_;

    return ret;
}

vec3f_t vec3f_zero(void) {
    return (vec3f_t){ 0 };
}

vec3f_t vec3f_add(vec3f_t vec1_, vec3f_t vec2_) {
    vec3f_t ret = { 0 };

    ret.elem[0] = vec1_.elem[0] + vec2_.elem[0];
    ret.elem[1] = vec1_.elem[1] + vec2_.elem[1];
    ret.elem[2] = vec1_.elem[2] + vec2_.elem[2];

    return ret;
}

vec3f_t vec3f_sub(vec3f_t vec1_, vec3f_t vec2_) {
    vec3f_t ret = { 0 };

    ret.elem[0] = vec1_.elem[0] - vec2_.elem[0];
    ret.elem[1] = vec1_.elem[1] - vec2_.elem[1];
    ret.elem[2] = vec1_.elem[2] - vec2_.elem[2];

    return ret;
}

vec3f_t vec3f_scale(vec3f_t vec_, float scale_) {
    vec3f_t ret = { 0 };

    ret.elem[0] = vec_.elem[0] * scale_;
    ret.elem[1] = vec_.elem[1] * scale_;
    ret.elem[2] = vec_.elem[2] * scale_;

    return ret;
}

vec3f_t vec3f_component_min(vec3f_t v1_, vec3f_t v2_) {
    vec3f_t tmp_v = { 0 };

    tmp_v.elem[0] = (v1_.elem[0] > v2_.elem[0]) ? v2_.elem[0] : v1_.elem[0];
    tmp_v.elem[1] = (v1_.elem[1] > v2_.elem[1]) ? v2_.elem[1] : v1_.elem[1];
    tmp_v.elem[2] = (v1_.elem[2] > v2_.elem[2]) ? v2_.elem[2] : v1_.elem[2];

    return tmp_v;
}

vec3f_t vec3f_component_max(vec3f_t v1_, vec3f_t v2_) {
    vec3f_t tmp_v = { 0 };

    tmp_v.elem[0] = (v1_.elem[0] < v2_.elem[0]) ? v2_.elem[0] : v1_.elem[0];
    tmp_v.elem[1] = (v1_.elem[1] < v2_.elem[1]) ? v2_.elem[1] : v1_.elem[1];
    tmp_v.elem[2] = (v1_.elem[2] < v2_.elem[2]) ? v2_.elem[2] : v1_.elem[2];

    return tmp_v;
}

bool vec3f_is_equal(vec3f_t a_, vec3f_t b_) {
    return a_.elem[0] == b_.elem[0] &&
           a_.elem[1] == b_.elem[1] &&
           a_.elem[2] == b_.elem[2];
}

float vec3f_dot(vec3f_t a_, vec3f_t b_) {
    return (a_.elem[0] * b_.elem[0]) + (a_.elem[1] * b_.elem[1]) + (a_.elem[2] * b_.elem[2]);
}

float vec3f_length_squared(vec3f_t vec_) {
    return (vec_.elem[0] * vec_.elem[0]) + (vec_.elem[1] * vec_.elem[1]) + (vec_.elem[2] * vec_.elem[2]);
}

float vec3f_length(vec3f_t vec_) {
    return sqrtf(vec3f_length_squared(vec_));
}

vec3f_t vec3f_normalize(vec3f_t vec_) {
    vec3f_t ret = vec3f_initialize(0.0f, 0.0f, 0.0f);

    const float length = vec3f_length(vec_);
    if(float_is_nearly_equal(length, 0.0f, FLOAT_EQUAL_EPS)) {
        return ret;
    }

    ret.elem[0] = vec_.elem[0] / length;
    ret.elem[1] = vec_.elem[1] / length;
    ret.elem[2] = vec_.elem[2] / length;

    return ret;
}

bool vec3f_is_normalized(vec3f_t vec_) {
    const float length = vec3f_length(vec_);
    if(float_is_nearly_equal(length, 1.0f, FLOAT_EQUAL_EPS)) {
        return true;
    }
    return false;
}

bool vec3f_is_finite(vec3f_t vec_) {
    if(!isfinite(vec_.elem[0]) || !isfinite(vec_.elem[1]) || !isfinite(vec_.elem[2])) {
        return false;
    }
    return true;
}

bool vec3f_is_nearly_equal(vec3f_t a_, vec3f_t b_, float tolerance_) {
    return float_is_nearly_equal(a_.elem[0], b_.elem[0], tolerance_) &&
           float_is_nearly_equal(a_.elem[1], b_.elem[1], tolerance_) &&
           float_is_nearly_equal(a_.elem[2], b_.elem[2], tolerance_);
}

vec3f_t vec3f_cross(vec3f_t vec1_, vec3f_t vec2_) {
    vec3f_t vec = { 0 };

    vec.elem[0] = vec1_.elem[1] * vec2_.elem[2] - vec1_.elem[2] * vec2_.elem[1];
    vec.elem[1] = vec1_.elem[2] * vec2_.elem[0] - vec1_.elem[0] * vec2_.elem[2];
    vec.elem[2] = vec1_.elem[0] * vec2_.elem[1] - vec1_.elem[1] * vec2_.elem[0];

    return vec;
}

vec4f_t vec4f_initialize(float x_, float y_, float z_, float w_) {
    vec4f_t ret = { 0 };

    ret.elem[0] = x_;
    ret.elem[1] = y_;
    ret.elem[2] = z_;
    ret.elem[3] = w_;

    return ret;
}

vec4f_t vec4f_zero(void) {
    return (vec4f_t){ 0 };
}

vec4f_t vec4f_add(vec4f_t vec1_, vec4f_t vec2_) {
    vec4f_t ret = { 0 };

    ret.elem[0] = vec1_.elem[0] + vec2_.elem[0];
    ret.elem[1] = vec1_.elem[1] + vec2_.elem[1];
    ret.elem[2] = vec1_.elem[2] + vec2_.elem[2];
    ret.elem[3] = vec1_.elem[3] + vec2_.elem[3];

    return ret;
}

vec4f_t vec4f_sub(vec4f_t a_, vec4f_t b_) {
    vec4f_t ret = { 0 };

    ret.elem[0] = a_.elem[0] - b_.elem[0];
    ret.elem[1] = a_.elem[1] - b_.elem[1];
    ret.elem[2] = a_.elem[2] - b_.elem[2];
    ret.elem[3] = a_.elem[3] - b_.elem[3];

    return ret;
}

vec4f_t vec4f_scale(vec4f_t vec_, float scale_) {
    vec4f_t ret = { 0 };

    ret.elem[0] = vec_.elem[0] * scale_;
    ret.elem[1] = vec_.elem[1] * scale_;
    ret.elem[2] = vec_.elem[2] * scale_;
    ret.elem[3] = vec_.elem[3] * scale_;

    return ret;
}

vec4f_t vec4f_component_min(vec4f_t a_, vec4f_t b_) {
    vec4f_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] > b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] > b_.elem[1]) ? b_.elem[1] : a_.elem[1];
    ret.elem[2] = (a_.elem[2] > b_.elem[2]) ? b_.elem[2] : a_.elem[2];
    ret.elem[3] = (a_.elem[3] > b_.elem[3]) ? b_.elem[3] : a_.elem[3];

    return ret;
}

vec4f_t vec4f_component_max(vec4f_t a_, vec4f_t b_) {
    vec4f_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] < b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] < b_.elem[1]) ? b_.elem[1] : a_.elem[1];
    ret.elem[2] = (a_.elem[2] < b_.elem[2]) ? b_.elem[2] : a_.elem[2];
    ret.elem[3] = (a_.elem[3] < b_.elem[3]) ? b_.elem[3] : a_.elem[3];

    return ret;
}

bool vec4f_is_equal(vec4f_t a_, vec4f_t b_) {
    return a_.elem[0] == b_.elem[0] &&
           a_.elem[1] == b_.elem[1] &&
           a_.elem[2] == b_.elem[2] &&
           a_.elem[3] == b_.elem[3];
}

float vec4f_dot(vec4f_t a_, vec4f_t b_) {
    return (a_.elem[0] * b_.elem[0]) + (a_.elem[1] * b_.elem[1]) + (a_.elem[2] * b_.elem[2]) + (a_.elem[3] * b_.elem[3]);
}

float vec4f_length_squared(vec4f_t vec_) {
    return (vec_.elem[0] * vec_.elem[0]) + (vec_.elem[1] * vec_.elem[1]) + (vec_.elem[2] * vec_.elem[2]) + (vec_.elem[3] * vec_.elem[3]);
}

float vec4f_length(vec4f_t vec_) {
    return sqrtf(vec4f_length_squared(vec_));
}

vec4f_t vec4f_normalize(vec4f_t vec_) {
    vec4f_t ret = vec4f_zero();

    const float length = vec4f_length(vec_);
    if(float_is_nearly_equal(length, 0.0f, FLOAT_EQUAL_EPS)) {
        return ret;
    }

    ret.elem[0] = vec_.elem[0] / length;
    ret.elem[1] = vec_.elem[1] / length;
    ret.elem[2] = vec_.elem[2] / length;
    ret.elem[3] = vec_.elem[3] / length;

    return ret;
}

bool vec4f_is_normalized(vec4f_t vec_) {
    return float_is_nearly_equal(vec4f_length(vec_), 1.0f, FLOAT_EQUAL_EPS);
}

bool vec4f_is_finite(vec4f_t vec_) {
    return isfinite(vec_.elem[0]) && isfinite(vec_.elem[1]) && isfinite(vec_.elem[2]) && isfinite(vec_.elem[3]);
}

bool vec4f_is_nearly_equal(vec4f_t a_, vec4f_t b_, float tolerance_) {
    return float_is_nearly_equal(a_.elem[0], b_.elem[0], tolerance_) &&
           float_is_nearly_equal(a_.elem[1], b_.elem[1], tolerance_) &&
           float_is_nearly_equal(a_.elem[2], b_.elem[2], tolerance_) &&
           float_is_nearly_equal(a_.elem[3], b_.elem[3], tolerance_);
}

vec4u8_t vec4u8_initialize(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_) {
    vec4u8_t ret = { 0 };

    ret.elem[0] = r_;
    ret.elem[1] = g_;
    ret.elem[2] = b_;
    ret.elem[3] = a_;

    return ret;
}

vec4u8_t vec4u8_zero(void) {
    return (vec4u8_t){ 0 };
}

vec4u8_t vec4u8_add(vec4u8_t a_, vec4u8_t b_) {
    vec4u8_t ret = { 0 };

    ret.elem[0] = (uint8_t)((uint32_t)a_.elem[0] + (uint32_t)b_.elem[0]);
    ret.elem[1] = (uint8_t)((uint32_t)a_.elem[1] + (uint32_t)b_.elem[1]);
    ret.elem[2] = (uint8_t)((uint32_t)a_.elem[2] + (uint32_t)b_.elem[2]);
    ret.elem[3] = (uint8_t)((uint32_t)a_.elem[3] + (uint32_t)b_.elem[3]);

    return ret;
}

vec4u8_t vec4u8_sub(vec4u8_t a_, vec4u8_t b_) {
    vec4u8_t ret = { 0 };

    ret.elem[0] = (uint8_t)((uint32_t)a_.elem[0] - (uint32_t)b_.elem[0]);
    ret.elem[1] = (uint8_t)((uint32_t)a_.elem[1] - (uint32_t)b_.elem[1]);
    ret.elem[2] = (uint8_t)((uint32_t)a_.elem[2] - (uint32_t)b_.elem[2]);
    ret.elem[3] = (uint8_t)((uint32_t)a_.elem[3] - (uint32_t)b_.elem[3]);

    return ret;
}

vec4u8_t vec4u8_scale(vec4u8_t vec_, uint8_t scale_) {
    vec4u8_t ret = { 0 };

    ret.elem[0] = (uint8_t)((uint32_t)vec_.elem[0] * (uint32_t)scale_);
    ret.elem[1] = (uint8_t)((uint32_t)vec_.elem[1] * (uint32_t)scale_);
    ret.elem[2] = (uint8_t)((uint32_t)vec_.elem[2] * (uint32_t)scale_);
    ret.elem[3] = (uint8_t)((uint32_t)vec_.elem[3] * (uint32_t)scale_);

    return ret;
}

vec4u8_t vec4u8_component_min(vec4u8_t a_, vec4u8_t b_) {
    vec4u8_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] > b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] > b_.elem[1]) ? b_.elem[1] : a_.elem[1];
    ret.elem[2] = (a_.elem[2] > b_.elem[2]) ? b_.elem[2] : a_.elem[2];
    ret.elem[3] = (a_.elem[3] > b_.elem[3]) ? b_.elem[3] : a_.elem[3];

    return ret;
}

vec4u8_t vec4u8_component_max(vec4u8_t a_, vec4u8_t b_) {
    vec4u8_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] < b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] < b_.elem[1]) ? b_.elem[1] : a_.elem[1];
    ret.elem[2] = (a_.elem[2] < b_.elem[2]) ? b_.elem[2] : a_.elem[2];
    ret.elem[3] = (a_.elem[3] < b_.elem[3]) ? b_.elem[3] : a_.elem[3];

    return ret;
}

bool vec4u8_is_equal(vec4u8_t a_, vec4u8_t b_) {
    return a_.elem[0] == b_.elem[0] &&
           a_.elem[1] == b_.elem[1] &&
           a_.elem[2] == b_.elem[2] &&
           a_.elem[3] == b_.elem[3];
}

vec4i8_t vec4i8_initialize(int8_t x_, int8_t y_, int8_t z_, int8_t w_) {
    vec4i8_t ret = { 0 };

    ret.elem[0] = x_;
    ret.elem[1] = y_;
    ret.elem[2] = z_;
    ret.elem[3] = w_;

    return ret;
}

vec4i8_t vec4i8_zero(void) {
    return (vec4i8_t){ 0 };
}

vec4i8_t vec4i8_add(vec4i8_t a_, vec4i8_t b_) {
    vec4i8_t ret = { 0 };

    ret.elem[0] = (int8_t)((int32_t)a_.elem[0] + (int32_t)b_.elem[0]);
    ret.elem[1] = (int8_t)((int32_t)a_.elem[1] + (int32_t)b_.elem[1]);
    ret.elem[2] = (int8_t)((int32_t)a_.elem[2] + (int32_t)b_.elem[2]);
    ret.elem[3] = (int8_t)((int32_t)a_.elem[3] + (int32_t)b_.elem[3]);

    return ret;
}

vec4i8_t vec4i8_sub(vec4i8_t a_, vec4i8_t b_) {
    vec4i8_t ret = { 0 };

    ret.elem[0] = (int8_t)((int32_t)a_.elem[0] - (int32_t)b_.elem[0]);
    ret.elem[1] = (int8_t)((int32_t)a_.elem[1] - (int32_t)b_.elem[1]);
    ret.elem[2] = (int8_t)((int32_t)a_.elem[2] - (int32_t)b_.elem[2]);
    ret.elem[3] = (int8_t)((int32_t)a_.elem[3] - (int32_t)b_.elem[3]);

    return ret;
}

vec4i8_t vec4i8_scale(vec4i8_t vec_, int8_t scale_) {
    vec4i8_t ret = { 0 };

    ret.elem[0] = (int8_t)((int32_t)vec_.elem[0] * (int32_t)scale_);
    ret.elem[1] = (int8_t)((int32_t)vec_.elem[1] * (int32_t)scale_);
    ret.elem[2] = (int8_t)((int32_t)vec_.elem[2] * (int32_t)scale_);
    ret.elem[3] = (int8_t)((int32_t)vec_.elem[3] * (int32_t)scale_);

    return ret;
}

vec4i8_t vec4i8_component_min(vec4i8_t a_, vec4i8_t b_) {
    vec4i8_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] > b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] > b_.elem[1]) ? b_.elem[1] : a_.elem[1];
    ret.elem[2] = (a_.elem[2] > b_.elem[2]) ? b_.elem[2] : a_.elem[2];
    ret.elem[3] = (a_.elem[3] > b_.elem[3]) ? b_.elem[3] : a_.elem[3];

    return ret;
}

vec4i8_t vec4i8_component_max(vec4i8_t a_, vec4i8_t b_) {
    vec4i8_t ret = { 0 };

    ret.elem[0] = (a_.elem[0] < b_.elem[0]) ? b_.elem[0] : a_.elem[0];
    ret.elem[1] = (a_.elem[1] < b_.elem[1]) ? b_.elem[1] : a_.elem[1];
    ret.elem[2] = (a_.elem[2] < b_.elem[2]) ? b_.elem[2] : a_.elem[2];
    ret.elem[3] = (a_.elem[3] < b_.elem[3]) ? b_.elem[3] : a_.elem[3];

    return ret;
}

bool vec4i8_is_equal(vec4i8_t a_, vec4i8_t b_) {
    return a_.elem[0] == b_.elem[0] &&
           a_.elem[1] == b_.elem[1] &&
           a_.elem[2] == b_.elem[2] &&
           a_.elem[3] == b_.elem[3];
}

void mat4f_zero(mat4x4f_t* out_mat_) {
    if(NULL == out_mat_) {
        return;
    }
    out_mat_->elem[0] = 0.0f;
    out_mat_->elem[1] = 0.0f;
    out_mat_->elem[2] = 0.0f;
    out_mat_->elem[3] = 0.0f;
    out_mat_->elem[4] = 0.0f;
    out_mat_->elem[5] = 0.0f;
    out_mat_->elem[6] = 0.0f;
    out_mat_->elem[7] = 0.0f;
    out_mat_->elem[8] = 0.0f;
    out_mat_->elem[9] = 0.0f;
    out_mat_->elem[10] = 0.0f;
    out_mat_->elem[11] = 0.0f;
    out_mat_->elem[12] = 0.0f;
    out_mat_->elem[13] = 0.0f;
    out_mat_->elem[14] = 0.0f;
    out_mat_->elem[15] = 0.0f;
}

void mat4f_identity(mat4x4f_t* out_mat_) {
    if(NULL == out_mat_) {
        return;
    }
    out_mat_->elem[0]  = 1.0f; out_mat_->elem[1]  = 0.0f; out_mat_->elem[2]  = 0.0f; out_mat_->elem[3]  = 0.0f;
    out_mat_->elem[4]  = 0.0f; out_mat_->elem[5]  = 1.0f; out_mat_->elem[6]  = 0.0f; out_mat_->elem[7]  = 0.0f;
    out_mat_->elem[8]  = 0.0f; out_mat_->elem[9]  = 0.0f; out_mat_->elem[10] = 1.0f; out_mat_->elem[11] = 0.0f;
    out_mat_->elem[12] = 0.0f; out_mat_->elem[13] = 0.0f; out_mat_->elem[14] = 0.0f; out_mat_->elem[15] = 1.0f;
}

void mat4f_mul(const mat4x4f_t* mat1_, const mat4x4f_t* mat2_, mat4x4f_t* out_mat_) {
    if(NULL == mat1_ || NULL == mat2_ || NULL == out_mat_) {
        return;
    }
    const float mat2_11 = mat2_->elem[0];
    const float mat2_12 = mat2_->elem[1];
    const float mat2_13 = mat2_->elem[2];
    const float mat2_14 = mat2_->elem[3];
    const float mat2_21 = mat2_->elem[4];
    const float mat2_22 = mat2_->elem[5];
    const float mat2_23 = mat2_->elem[6];
    const float mat2_24 = mat2_->elem[7];
    const float mat2_31 = mat2_->elem[8];
    const float mat2_32 = mat2_->elem[9];
    const float mat2_33 = mat2_->elem[10];
    const float mat2_34 = mat2_->elem[11];
    const float mat2_41 = mat2_->elem[12];
    const float mat2_42 = mat2_->elem[13];
    const float mat2_43 = mat2_->elem[14];
    const float mat2_44 = mat2_->elem[15];
    {
        const float mat1_11 = mat1_->elem[0];
        const float mat1_12 = mat1_->elem[1];
        const float mat1_13 = mat1_->elem[2];
        const float mat1_14 = mat1_->elem[3];
        out_mat_->elem[0]  = mat1_11 * mat2_11 + mat1_12 * mat2_21 + mat1_13 * mat2_31 + mat1_14 * mat2_41;
        out_mat_->elem[1]  = mat1_11 * mat2_12 + mat1_12 * mat2_22 + mat1_13 * mat2_32 + mat1_14 * mat2_42;
        out_mat_->elem[2]  = mat1_11 * mat2_13 + mat1_12 * mat2_23 + mat1_13 * mat2_33 + mat1_14 * mat2_43;
        out_mat_->elem[3]  = mat1_11 * mat2_14 + mat1_12 * mat2_24 + mat1_13 * mat2_34 + mat1_14 * mat2_44;
    }
    {
        const float mat1_21 = mat1_->elem[4];
        const float mat1_22 = mat1_->elem[5];
        const float mat1_23 = mat1_->elem[6];
        const float mat1_24 = mat1_->elem[7];
        out_mat_->elem[4]  = mat1_21 * mat2_11 + mat1_22 * mat2_21 + mat1_23 * mat2_31 + mat1_24 * mat2_41;
        out_mat_->elem[5]  = mat1_21 * mat2_12 + mat1_22 * mat2_22 + mat1_23 * mat2_32 + mat1_24 * mat2_42;
        out_mat_->elem[6]  = mat1_21 * mat2_13 + mat1_22 * mat2_23 + mat1_23 * mat2_33 + mat1_24 * mat2_43;
        out_mat_->elem[7]  = mat1_21 * mat2_14 + mat1_22 * mat2_24 + mat1_23 * mat2_34 + mat1_24 * mat2_44;
    }
    {
        const float mat1_31 = mat1_->elem[8];
        const float mat1_32 = mat1_->elem[9];
        const float mat1_33 = mat1_->elem[10];
        const float mat1_34 = mat1_->elem[11];
        out_mat_->elem[8]  = mat1_31 * mat2_11 + mat1_32 * mat2_21 + mat1_33 * mat2_31 + mat1_34 * mat2_41;
        out_mat_->elem[9]  = mat1_31 * mat2_12 + mat1_32 * mat2_22 + mat1_33 * mat2_32 + mat1_34 * mat2_42;
        out_mat_->elem[10] = mat1_31 * mat2_13 + mat1_32 * mat2_23 + mat1_33 * mat2_33 + mat1_34 * mat2_43;
        out_mat_->elem[11] = mat1_31 * mat2_14 + mat1_32 * mat2_24 + mat1_33 * mat2_34 + mat1_34 * mat2_44;
    }
    {
        const float mat1_41 = mat1_->elem[12];
        const float mat1_42 = mat1_->elem[13];
        const float mat1_43 = mat1_->elem[14];
        const float mat1_44 = mat1_->elem[15];
        out_mat_->elem[12] = mat1_41 * mat2_11 + mat1_42 * mat2_21 + mat1_43 * mat2_31 + mat1_44 * mat2_41;
        out_mat_->elem[13] = mat1_41 * mat2_12 + mat1_42 * mat2_22 + mat1_43 * mat2_32 + mat1_44 * mat2_42;
        out_mat_->elem[14] = mat1_41 * mat2_13 + mat1_42 * mat2_23 + mat1_43 * mat2_33 + mat1_44 * mat2_43;
        out_mat_->elem[15] = mat1_41 * mat2_14 + mat1_42 * mat2_24 + mat1_43 * mat2_34 + mat1_44 * mat2_44;
    }
}

void mat4f_transpose(mat4x4f_t* mat_) {
    if(NULL == mat_) {
        return;
    }
    {
        // (1, 2) <-> (2, 1)
        const float tmp = mat_->elem[1];
        mat_->elem[1] = mat_->elem[4];
        mat_->elem[4] = tmp;
    }
    {
        // (1, 3) <-> (3, 1)
        const float tmp = mat_->elem[2];
        mat_->elem[2] = mat_->elem[8];
        mat_->elem[8] = tmp;
    }
    {
        // (1, 4) <-> (4, 1)
        const float tmp = mat_->elem[3];
        mat_->elem[3] = mat_->elem[12];
        mat_->elem[12] = tmp;
    }
    {
        // (2, 3) <-> (3, 2)
        const float tmp = mat_->elem[6];
        mat_->elem[6] = mat_->elem[9];
        mat_->elem[9] = tmp;
    }
    {
        // (2, 4) <-> (4, 2)
        const float tmp = mat_->elem[7];
        mat_->elem[7] = mat_->elem[13];
        mat_->elem[13] = tmp;
    }
    {
        // (3, 4) <-> (4, 3)
        const float tmp = mat_->elem[11];
        mat_->elem[11] = mat_->elem[14];
        mat_->elem[14] = tmp;
    }
}

void mat4f_copy(const mat4x4f_t* src_, mat4x4f_t* dst_) {
    if(NULL == src_ || NULL == dst_) {
        return;
    }
    dst_->elem[0] = src_->elem[0];
    dst_->elem[1] = src_->elem[1];
    dst_->elem[2] = src_->elem[2];
    dst_->elem[3] = src_->elem[3];
    dst_->elem[4] = src_->elem[4];
    dst_->elem[5] = src_->elem[5];
    dst_->elem[6] = src_->elem[6];
    dst_->elem[7] = src_->elem[7];
    dst_->elem[8] = src_->elem[8];
    dst_->elem[9] = src_->elem[9];
    dst_->elem[10] = src_->elem[10];
    dst_->elem[11] = src_->elem[11];
    dst_->elem[12] = src_->elem[12];
    dst_->elem[13] = src_->elem[13];
    dst_->elem[14] = src_->elem[14];
    dst_->elem[15] = src_->elem[15];
}

bool mat4f_inverse(mat4x4f_t* mat_) {
    if(NULL == mat_) {
        return false;
    }

    const float m11 = mat_->elem[0];  const float m12 = mat_->elem[1];  const float m13 = mat_->elem[2];  const float m14 = mat_->elem[3];
    const float m21 = mat_->elem[4];  const float m22 = mat_->elem[5];  const float m23 = mat_->elem[6];  const float m24 = mat_->elem[7];
    const float m31 = mat_->elem[8];  const float m32 = mat_->elem[9];  const float m33 = mat_->elem[10]; const float m34 = mat_->elem[11];
    const float m41 = mat_->elem[12]; const float m42 = mat_->elem[13]; const float m43 = mat_->elem[14]; const float m44 = mat_->elem[15];

    // 行列式の計算
    float det = m11 * m22 * m33 * m44; det += m11 * m23 * m34 * m42; det += m11 * m24 * m32 * m43;
    det -= m11 * m24 * m33 * m42; det -= m11 * m23 * m32 * m44; det -= m11 * m22 * m34 * m43;
    det -= m12 * m21 * m33 * m44; det -= m13 * m21 * m34 * m42; det -= m14 * m21 * m32 * m43;
    det += m14 * m21 * m33 * m42; det += m13 * m21 * m32 * m44; det += m12 * m21 * m34 * m43;
    det += m12 * m23 * m31 * m44; det += m13 * m24 * m31 * m42; det += m14 * m22 * m31 * m43;
    det -= m14 * m23 * m31 * m42; det -= m13 * m22 * m31 * m44; det -= m12 * m24 * m31 * m43;
    det -= m12 * m23 * m34 * m41; det -= m13 * m24 * m32 * m41; det -= m14 * m22 * m33 * m41;
    det += m14 * m23 * m32 * m41; det += m13 * m22 * m34 * m41; det += m12 * m24 * m33 * m41;
    const float tmp = (det > 0.0f) ? det : (-1.0f * det);
    if(tmp <= DET_EPS) {
        return false;
    }

    // 逆行列の計算
    mat_->elem[0]  = (m22 * m33 * m44 + m23 * m34 * m42 + m24 * m32 * m43 - m24 * m33 * m42 - m23 * m32 * m44 - m22 * m34 * m43) / det;
    mat_->elem[1]  = (-1.0f * m12 * m33 * m44 - m13 * m34 * m42 - m14 * m32 * m43 + m14 * m33 * m42 + m13 * m32 * m44 + m12 * m34 * m43) / det;
    mat_->elem[2]  = (m12 * m23 * m44 + m13 * m24 * m42 + m14 * m22 * m43 - m14 * m23 * m42 - m13 * m22 * m44 - m12 * m24 * m43) / det;
    mat_->elem[3]  = (-1.0f * m12 * m23 * m34 - m13 * m24 * m32 - m14 * m22 * m33 + m14 * m23 * m32 + m13 * m22 * m34 + m12 * m24 * m33) / det;

    mat_->elem[4]  = (-1.0f * m21 * m33 * m44 - m23 * m34 * m41 - m24 * m31 * m43 + m24 * m33 * m41 + m23 * m31 * m44 + m21 * m34 * m43) / det;
    mat_->elem[5]  = (m11 * m33 * m44 + m13 * m34 * m41 + m14 * m31 * m43 - m14 * m33 * m41 - m13 * m31 * m44 - m11 * m34 * m43) / det;
    mat_->elem[6]  = (-1.0f * m11 * m23 * m44 - m13 * m24 * m41 - m14 * m21 * m43 + m14 * m23 * m41 + m13 * m21 * m44 + m11 * m24 * m43) / det;
    mat_->elem[7]  = (m11 * m23 * m34 + m13 * m24 * m31 + m14 * m21 * m33 - m14 * m23 * m31 - m13 * m21 * m34 - m11 * m24 * m33) / det;

    mat_->elem[8]  = (m21 * m32 * m44 + m22 * m34 * m41 + m24 * m31 * m42 - m24 * m32 * m41 - m22 * m31 * m44 - m21 * m34 * m42) / det;
    mat_->elem[9]  = (-1.0f * m11 * m32 * m44 - m12 * m34 * m41 - m14 * m31 * m42 + m14 * m32 * m41 + m12 * m31 * m44 + m11 * m34 * m42) / det;
    mat_->elem[10] = (m11 * m22 * m44 + m12 * m24 * m41 + m14 * m21 * m42 - m14 * m22 * m41 - m12 * m21 * m44 - m11 * m24 * m42) / det;
    mat_->elem[11] = (-1.0f * m11 * m22 * m34 - m12 * m24 * m31 - m14 * m21 * m32 + m14 * m22 * m31 + m12 * m21 * m34 + m11 * m24 * m32) / det;

    mat_->elem[12] = (-1.0f * m21 * m32 * m43 - m22 * m33 * m41 - m23 * m31 * m42 + m23 * m32 * m41 + m22 * m31 * m43 + m21 * m33 * m42) / det;
    mat_->elem[13] = (m11 * m32 * m43 + m12 * m33 * m41 + m13 * m31 * m42 - m13 * m32 * m41 - m12 * m31 * m43 - m11 * m33 * m42) / det;
    mat_->elem[14] = (-1.0f * m11 * m22 * m43 - m12 * m23 * m41 - m13 * m21 * m42 + m13 * m22 * m41 + m12 * m21 * m43 + m11 * m23 * m42) / det;
    mat_->elem[15] = (m11 * m22 * m33 + m12 * m23 * m31 + m13 * m21 * m32 - m13 * m22 * m31 - m12 * m21 * m33 - m11 * m23 * m32) / det;

    return true;
}

vec4f_t mat4f_vec4f_mul(const mat4x4f_t* mat_, vec4f_t vec_) {
    vec4f_t ret = { 0 };

    if(NULL == mat_) {
        return ret;
    }
    const float x = vec_.elem[0];
    const float y = vec_.elem[1];
    const float z = vec_.elem[2];
    const float w = vec_.elem[3];

    ret.elem[0] = mat_->elem[0]  * x + mat_->elem[1]  * y + mat_->elem[2]  * z + mat_->elem[3]  * w;
    ret.elem[1] = mat_->elem[4]  * x + mat_->elem[5]  * y + mat_->elem[6]  * z + mat_->elem[7]  * w;
    ret.elem[2] = mat_->elem[8]  * x + mat_->elem[9]  * y + mat_->elem[10] * z + mat_->elem[11] * w;
    ret.elem[3] = mat_->elem[12] * x + mat_->elem[13] * y + mat_->elem[14] * z + mat_->elem[15] * w;

    return ret;
}

void mat4f_translation(vec3f_t position_, mat4x4f_t* mat_) {
    if(NULL == mat_) {
        return;
    }

    mat4f_identity(mat_);
    mat_->elem[3] = position_.elem[0];
    mat_->elem[7] = position_.elem[1];
    mat_->elem[11] = position_.elem[2];
}

void mat4f_rot_x(float radian_, mat4x4f_t* mat_) {
    if(NULL == mat_) {
        return;
    }

    mat4f_identity(mat_);
    mat_->elem[5] = cosf(radian_);
    mat_->elem[6] = -1.0f * sinf(radian_);
    mat_->elem[9] = sinf(radian_);
    mat_->elem[10] = cosf(radian_);
}

void mat4f_rot_y(float radian_, mat4x4f_t* mat_) {
    if(NULL == mat_) {
        return;
    }

    mat4f_identity(mat_);
    mat_->elem[0] = cosf(radian_);
    mat_->elem[2] = sinf(radian_);
    mat_->elem[8] = -1.0f * sinf(radian_);
    mat_->elem[10] = cosf(radian_);
}

void mat4f_rot_z(float radian_, mat4x4f_t* mat_) {
    if(NULL == mat_) {
        return;
    }

    mat4f_identity(mat_);
    mat_->elem[0] = cosf(radian_);
    mat_->elem[1] = -1.0f * sinf(radian_);
    mat_->elem[4] = sinf(radian_);
    mat_->elem[5] = cosf(radian_);
}

void mat4f_rot_xyz(float x_radian_, float y_radian_, float z_radian_, mat4x4f_t* mat_) {
    if(NULL == mat_) {
        return;
    }

    mat4x4f_t x_rot = { 0 };
    mat4x4f_t y_rot = { 0 };
    mat4x4f_t z_rot = { 0 };
    mat4x4f_t tmp = { 0 };

    mat4f_rot_x(x_radian_, &x_rot);
    mat4f_rot_y(y_radian_, &y_rot);
    mat4f_rot_z(z_radian_, &z_rot);
    mat4f_mul(&x_rot, &y_rot, &tmp);
    mat4f_mul(&tmp, &z_rot, mat_);
}

vec3f_t mat4f_transform_point(const mat4x4f_t* mat_, vec3f_t point_) {
    vec3f_t ret = { 0 };

    vec4f_t tmp_vec = { 0 };

    if(NULL == mat_) {
        return ret;
    }

    tmp_vec = vec4f_initialize(point_.elem[0], point_.elem[1], point_.elem[2], 1.0f);
    tmp_vec = mat4f_vec4f_mul(mat_, tmp_vec);

    ret = vec3f_initialize(tmp_vec.elem[0], tmp_vec.elem[1], tmp_vec.elem[2]);

    return ret;
}

vec3f_t mat4f_transform_direction(const mat4x4f_t* mat_, vec3f_t direction_) {
    vec3f_t ret = { 0 };

    vec4f_t tmp_vec = { 0 };

    if(NULL == mat_) {
        return ret;
    }

    tmp_vec = vec4f_initialize(direction_.elem[0], direction_.elem[1], direction_.elem[2], 0.0f);
    tmp_vec = mat4f_vec4f_mul(mat_, tmp_vec);

    ret = vec3f_initialize(tmp_vec.elem[0], tmp_vec.elem[1], tmp_vec.elem[2]);

    return ret;
}

bool mat4f_is_finite(const mat4x4f_t* mat_) {
    if(NULL == mat_) {
        return false;
    }
    for(uint8_t i = 0; i != 16; ++i) {
        if(!isfinite(mat_->elem[i])) {
            return false;
        }
    }
    return true;
}
