// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/core/renderer_types.h"

#include <stdbool.h>
#include <stddef.h>

#include "engine/base/intmath.h"

bool buffer_usage_is_valid(buffer_usage_t usage_) {
    switch(usage_) {
    case BUFFER_USAGE_DYNAMIC:
        return true;
    case BUFFER_USAGE_STATIC:
        return true;
    default:
        return false;
    }
}

bool rendering_primitive_is_valid(rendering_primitive_t primitive_) {
    switch(primitive_) {
    case RENDERING_PRIMITIVE_LINES:
        return true;
    case RENDERING_PRIMITIVE_TRIANGLES:
        return true;
    case RENDERING_PRIMITIVE_POINTS:
        return true;
    default:
        return false;
    }
}

bool draw_range_is_valid(const draw_range_t* draw_range_) {
    size_t size = 0;

    if(NULL == draw_range_) {
        return false;
    }
    if(0 == draw_range_->count) {
        return false;
    }
    if(!size_add_checked(draw_range_->count, draw_range_->first, &size)) {
        return false;
    }
    return true;
}

bool gpu_buffer_target_is_valid(gpu_buffer_target_t target_) {
    switch(target_) {
    case GPU_BUFFER_TARGET_VERTEX:
        return true;
    case GPU_BUFFER_TARGET_INDEX:
        return true;
    case GPU_BUFFER_TARGET_TRANSFER:
        return true;
    default:
        return false;
    }
}

bool index_type_is_valid(index_type_t index_type_) {
    switch(index_type_) {
    case INDEX_TYPE_U16:
        return true;
    case INDEX_TYPE_U32:
        return true;
    default:
        return false;
    }
}

bool texture_unit_index_is_valid(texture_unit_index_t unit_index_) {
    switch(unit_index_) {
    case TEXTURE_UNIT_DIFFUSE:
        return true;
    case TEXTURE_UNIT_NORMAL:
        return true;
    case TEXTURE_UNIT_SPECULAR:
        return true;
    default:
        return false;
    }
}
