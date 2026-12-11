// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/base/progress_bar.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

// AI(ChatGPT) Generated.
bool progress_bar_generate(size_t value_, size_t capacity_, size_t width_, char* out_str_, size_t out_str_size_) {
    size_t accumulated_progress = 0;
    size_t filled_width = 0;
    size_t fill_threshold = 0;
    size_t index = 0;

    if(NULL == out_str_) {
        return false;
    }
    if(0 == capacity_ || capacity_ < value_) {
        return false;
    }
    if(0 == width_ || SIZE_MAX - 3 < width_) {
        return false;
    }
    if(out_str_size_ < width_ + 3) {
        return false;
    }

    // filled_width = (value_ x width_) / capacity_
    // value_ x width_のoverflowを起こさないためにループで計算する
    // 加算後の進捗量がcapacity_以上になるために必要な
    // 加算前の進捗量を算出する。
    fill_threshold = capacity_ - value_;
    for(index = 0; index < width_; index++) {
        if(fill_threshold <= accumulated_progress) {
            // 1文字分の進捗量に到達する。
            // Overflow回避のため、加算と減算をまとめて行う。
            // progress + value - capacity
            // = progress - (capacity - value)
            accumulated_progress -= fill_threshold;
            filled_width++;
        } else {
            // 1文字分の進捗量に到達しないため、
            // 今回の進捗量を蓄積する。
            accumulated_progress += value_;
        }
    }

    out_str_[0] = '[';

    for(index = 0; index < width_; index++) {
        out_str_[index + 1] = (index < filled_width) ? '=' : ' ';
    }

    out_str_[width_ + 1] = ']';
    out_str_[width_ + 2] = '\0';

    return true;
}
