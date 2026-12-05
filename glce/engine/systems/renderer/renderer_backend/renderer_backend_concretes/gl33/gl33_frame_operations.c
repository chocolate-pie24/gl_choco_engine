// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_backend/renderer_backend_concretes/gl33/gl33_frame_operations.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <GL/glew.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"
#include "engine/systems/renderer/renderer_backend/core/renderer_backend_err_utils.h"
#include "engine/systems/renderer/renderer_backend/vtables/renderer_backend_frame_operations_vtable.h"

static void gl33_depth_test_set(bool enable_);
static void gl33_blend_set(bool enable_);
static renderer_backend_result_t gl33_viewport_set(int32_t x_, int32_t y_, int32_t framebuffer_width_, int32_t framebuffer_height_);
static void gl33_framebuffer_clear(uint32_t mask_);
static renderer_backend_result_t gl33_renderer_draw_arrays(rendering_primitive_t primitive_, const draw_range_t* draw_range_);
static renderer_backend_result_t gl33_renderer_draw_elements(rendering_primitive_t primitive_, index_type_t index_type_, const draw_range_t* vertex_range_, const draw_range_t* index_range_);

static renderer_backend_result_t resolve_index(index_type_t type_, size_t first_, GLenum* out_type_, uintptr_t* out_index_offset_);

static const renderer_frame_operations_vtable_t s_gl33_frame_operations_vtable = {
    .renderer_set_depth_test = gl33_depth_test_set,
    .renderer_blend_set = gl33_blend_set,
    .renderer_viewport_set = gl33_viewport_set,
    .renderer_framebuffer_clear = gl33_framebuffer_clear,
    .renderer_draw_arrays = gl33_renderer_draw_arrays,
    .renderer_draw_elements = gl33_renderer_draw_elements,
};

const renderer_frame_operations_vtable_t* gl33_frame_operations_vtable_get(void) {
    return &s_gl33_frame_operations_vtable;
}

static void gl33_depth_test_set(bool enable_) {
    if(enable_) {
        glEnable(GL_DEPTH_TEST);
    } else {
        glDisable(GL_DEPTH_TEST);
    }
}

static void gl33_blend_set(bool enable_) {
    if(enable_) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    } else {
        glDisable(GL_BLEND);
    }
}

static renderer_backend_result_t gl33_viewport_set(int32_t x_, int32_t y_, int32_t framebuffer_width_, int32_t framebuffer_height_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    if(0 > x_ || 0 > y_) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_viewport_set(%s) - Provided x_ or y_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(0 > framebuffer_width_ || 0 > framebuffer_height_) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_viewport_set(%s) - Provided framebuffer_width_ or framebuffer_height_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(0 == framebuffer_width_ || 0 == framebuffer_height_) {
        ret = RENDERER_BACKEND_SUCCESS;
        goto cleanup;
    }

    glViewport(x_, y_, framebuffer_width_, framebuffer_height_);

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

static void gl33_framebuffer_clear(uint32_t mask_) {
    GLbitfield gl_mask = 0;

    if(mask_ & RENDERER_CLEAR_COLOR_BIT) {
        gl_mask |= GL_COLOR_BUFFER_BIT;
    }
    if(mask_ & RENDERER_CLEAR_DEPTH_BIT) {
        gl_mask |= GL_DEPTH_BUFFER_BIT;
    }
    if(mask_ & RENDERER_CLEAR_STENCIL_BIT) {
        gl_mask |= GL_STENCIL_BUFFER_BIT;
    }

    glClear(gl_mask);
}

static renderer_backend_result_t gl33_renderer_draw_arrays(rendering_primitive_t primitive_, const draw_range_t* draw_range_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    int32_t first_vertex_count = 0;
    int32_t vertex_count = 0;

    IF_ARG_NULL_GOTO_CLEANUP(draw_range_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!draw_range_is_valid(draw_range_)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_renderer_draw_arrays(%s) - Provided draw_range_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!size_to_i32_checked(draw_range_->first, &first_vertex_count) || !size_to_i32_checked(draw_range_->count, &vertex_count)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_renderer_draw_arrays(%s) - Provided draw_range_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    switch(primitive_) {
    case RENDERING_PRIMITIVE_LINES:
        glDrawArrays(GL_LINES, first_vertex_count, vertex_count);
        break;
    case RENDERING_PRIMITIVE_TRIANGLES:
        glDrawArrays(GL_TRIANGLES, first_vertex_count, vertex_count);
        break;
    case RENDERING_PRIMITIVE_POINTS:
        glDrawArrays(GL_POINTS, first_vertex_count, vertex_count);
        break;
    default:
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_renderer_draw_arrays(%s) - Provided primitive_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

static renderer_backend_result_t gl33_renderer_draw_elements(rendering_primitive_t primitive_, index_type_t index_type_, const draw_range_t* vertex_range_, const draw_range_t* index_range_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    int32_t index_count = 0;
    int32_t base_vertex = 0;
    uintptr_t index_offset = 0;

    GLenum index_type = GL_NONE;

    IF_ARG_NULL_GOTO_CLEANUP(vertex_range_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(index_range_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!draw_range_is_valid(vertex_range_)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_renderer_draw_elements(%s) - Provided vertex_range_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(!draw_range_is_valid(index_range_)) {
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_renderer_draw_elements(%s) - Provided index_range_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(!size_to_i32_checked(vertex_range_->first, &base_vertex)) {
        ret = RENDERER_BACKEND_OVERFLOW;
        ERROR_MESSAGE("gl33_renderer_draw_elements(%s) - Base vertex conversion failed.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    if(!size_to_i32_checked(index_range_->count, &index_count)) {
        ret = RENDERER_BACKEND_OVERFLOW;
        ERROR_MESSAGE("gl33_renderer_draw_elements(%s) - Index count conversion failed.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }
    ret = resolve_index(index_type_, index_range_->first, &index_type, &index_offset);
    if(RENDERER_BACKEND_SUCCESS != ret) {
        ERROR_MESSAGE("gl33_renderer_draw_elements(%s) - resolve_index failed.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    switch(primitive_) {
    case RENDERING_PRIMITIVE_LINES:
        glDrawElementsBaseVertex(GL_LINES, index_count, index_type, (const void*)index_offset, base_vertex);
        break;
    case RENDERING_PRIMITIVE_TRIANGLES:
        glDrawElementsBaseVertex(GL_TRIANGLES, index_count, index_type, (const void*)index_offset, base_vertex);
        break;
    case RENDERING_PRIMITIVE_POINTS:
        glDrawElementsBaseVertex(GL_POINTS, index_count, index_type, (const void*)index_offset, base_vertex);
        break;
    default:
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        ERROR_MESSAGE("gl33_renderer_draw_elements(%s) - Provided primitive_ is not valid.", renderer_backend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}

static renderer_backend_result_t resolve_index(index_type_t type_, size_t first_, GLenum* out_type_, uintptr_t* out_index_offset_) {
    renderer_backend_result_t ret = RENDERER_BACKEND_INVALID_ARGUMENT;

    size_t index_size = 0;
    size_t tmp_offset = 0;
    uintptr_t tmp_index_offset = 0;
    GLenum tmp_type = GL_NONE;

    IF_ARG_NULL_GOTO_CLEANUP(out_type_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_index_offset_, ret, RENDERER_BACKEND_INVALID_ARGUMENT);

    switch(type_) {
    case INDEX_TYPE_U16:
        tmp_type = GL_UNSIGNED_SHORT;
        index_size = sizeof(uint16_t);
        break;
    case INDEX_TYPE_U32:
        tmp_type = GL_UNSIGNED_INT;
        index_size = sizeof(uint32_t);
        break;
    default:
        ret = RENDERER_BACKEND_INVALID_ARGUMENT;
        goto cleanup;
    }

    if(!size_mul_checked(first_, index_size, &tmp_offset)) {
        ret = RENDERER_BACKEND_OVERFLOW;
        goto cleanup;
    }
    if(!size_to_uintptr_checked(tmp_offset, &tmp_index_offset)) {
        ret = RENDERER_BACKEND_OVERFLOW;
        goto cleanup;
    }

    *out_type_ = tmp_type;
    *out_index_offset_ = tmp_index_offset;

    ret = RENDERER_BACKEND_SUCCESS;

cleanup:
    return ret;
}
