// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"

#include <stddef.h>
#include <stdbool.h>

#include "engine/memory/gpu_allocators/range_allocator/range_allocator.h"

#include "engine/systems/renderer/core/renderer_types.h"

bool gpu_buffer_range_is_valid(const gpu_buffer_range_t* buffer_range_) {
    if(NULL == buffer_range_) {
        return false;
    }
    if(!draw_range_is_valid(&buffer_range_->draw_range)) {
        return false;
    }
    if(!range_allocation_is_valid(&buffer_range_->allocation_info)) {
        return false;
    }
    return true;
}
