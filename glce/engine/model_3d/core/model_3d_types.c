// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/model_3d/core/model_3d_types.h"

#include <stdint.h>
#include <stdbool.h>

bool model_3d_type_is_valid(model_3d_type_t type_) {
    switch(type_) {
    case MODEL_3D_TYPE_UNTEXTURED:
        return true;
    case MODEL_3D_TYPE_TEXTURED:
        return true;
    default:
        return false;
    }
}

bool model_3d_coordinate_is_valid(model_3d_coordinate_t coordinate_) {
    if(!vec3f_is_finite(coordinate_.rotation)) {
        return false;
    }
    if(!vec3f_is_finite(coordinate_.translate)) {
        return false;
    }
    return true;
}
