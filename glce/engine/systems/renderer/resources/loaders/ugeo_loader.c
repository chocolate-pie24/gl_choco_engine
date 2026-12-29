// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/loaders/ugeo_loader.h"

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <inttypes.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"
#include "engine/core/file_io/fs_types.h"
#include "engine/core/filesystem/filesystem.h"
#include "engine/core/buffer_utils/buffer_utils.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/core/loader_err_utils.h"

// ============================================================
// Private Type Definitions
// ============================================================
enum {
    UGEO_HEADER_SIZE = 64,
    UGEO_V1_VERTEX_SIZE = 16,
};

typedef struct {
    uint16_t version;

    uint32_t vertex_count;
} ugeo_header_t;

// ============================================================
// Private Function Declarations
// ============================================================
static loader_result_t header_load(filesystem_t* filesystem_, ugeo_header_t* out_header_);

// for format version1.
static loader_result_t vertex_v1_load(filesystem_t* filesystem_, size_t vertex_count_, point_normal_vertex_t* out_vertices_);
static loader_result_t vertex_v1_decode(char* buff_, point_normal_vertex_t* out_vertex_);

loader_result_t ugeo_loader_load(const char* fullpath_, size_t* out_vertex_count_, point_normal_vertex_t** out_vertices_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    filesystem_result_t ret_filesystem = FILESYSTEM_INVALID_ARGUMENT;
    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    filesystem_t* filesystem = NULL;
    point_normal_vertex_t* tmp_vertices = NULL;

    ugeo_header_t header = { 0 };
    size_t vertex_allocation_size = 0;
    size_t read_bytes = 0;
    bool close_success = false;
    char buff[2] = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(fullpath_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertex_count_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertices_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_vertices_, ret, LOADER_BAD_OPERATION);
    if('\0' == fullpath_[0]) {
        ret = LOADER_INVALID_ARGUMENT;
        ERROR_MESSAGE("ugeo_loader_load(%s) - Provided fullpath_ is not valid.", loader_result_to_str(ret));
        goto cleanup;
    }

    ret_filesystem = filesystem_create(&filesystem, fullpath_, FS_OPEN_MODE_READ_BINARY);
    if(FILESYSTEM_SUCCESS != ret_filesystem) {
        ret = loader_result_convert_filesystem(ret_filesystem);
        ERROR_MESSAGE("ugeo_loader_load(%s) - filesystem_create failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    // Header load.
    ret = header_load(filesystem, &header);
    if(LOADER_SUCCESS != ret) {
        ERROR_MESSAGE("ugeo_loader_load(%s) - header_load failed.", loader_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(header.vertex_count, sizeof(point_normal_vertex_t), &vertex_allocation_size)) {
        ret = LOADER_OVERFLOW;
        ERROR_MESSAGE("ugeo_loader_load(%s) - Vertex array overflow.", loader_result_to_str(ret));
        goto cleanup;
    }

    // Temporary resource allocation.
    ret_general_allocator = general_allocator_allocate(vertex_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_vertices);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = loader_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("ugeo_loader_load(%s) - general_allocator_allocate failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    // Vertex, Index load.
    if(1 == header.version) {
        ret = vertex_v1_load(filesystem, header.vertex_count, tmp_vertices);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("ugeo_loader_load(%s) - vertex_load failed.", loader_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("ugeo_loader_load(%s) - Provided file format is not valid.", loader_result_to_str(ret));
        goto cleanup;
    }

    ret_filesystem = filesystem_byte_read(filesystem, 1, &read_bytes, buff);    // ファイル末尾のEOFチェック
    if(FILESYSTEM_SUCCESS == ret_filesystem) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("ugeo_loader_load(%s) - Trailing data found.", loader_result_to_str(ret));
        goto cleanup;
    }
    if(FILESYSTEM_EOF != ret_filesystem) {
        ret = loader_result_convert_filesystem(ret_filesystem);
        ERROR_MESSAGE("ugeo_loader_load(%s) - filesystem_byte_read failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    filesystem_destroy(&filesystem, &close_success);
    if(!close_success) {
        ret = LOADER_RUNTIME_ERROR;
        ERROR_MESSAGE("ugeo_loader_load(%s) - File close failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    // Output.
    *out_vertex_count_ = header.vertex_count;
    *out_vertices_ = tmp_vertices;

    tmp_vertices = NULL;

    ret = LOADER_SUCCESS;

cleanup:
    if(LOADER_DATA_CORRUPTED == ret || LOADER_SUCCESS == ret) {
        return ret;
    }
    if(NULL != filesystem) {
        filesystem_destroy(&filesystem, &close_success);
        if(!close_success) {
            ret = LOADER_RUNTIME_ERROR;
            ERROR_MESSAGE("ugeo_loader_load(%s) - File close fialed.", loader_result_to_str(ret));
            // CORRUPTEDではないので後続のリソース解放は行うためにreturnしない
        }
    }
    if(NULL != tmp_vertices) {
        general_allocator_free((void**)&tmp_vertices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    return ret;
}

void ugeo_loader_vertices_destroy(point_normal_vertex_t** vertices_) {
    if(NULL == vertices_ || NULL == *vertices_) {
        return;
    }

    general_allocator_free((void**)vertices_, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
}

static loader_result_t header_load(filesystem_t* filesystem_, ugeo_header_t* out_header_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    filesystem_result_t ret_filesystem = FILESYSTEM_INVALID_ARGUMENT;

    char header_buff[UGEO_HEADER_SIZE] = { 0 };
    size_t read_bytes = 0;
    uint16_t tmp_version = 0;
    uint32_t tmp_vertex_count = 0;

    IF_ARG_NULL_GOTO_CLEANUP(filesystem_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_header_, ret, LOADER_INVALID_ARGUMENT);

    ret_filesystem = filesystem_byte_read(filesystem_, UGEO_HEADER_SIZE, &read_bytes, header_buff);
    if(FILESYSTEM_EOF == ret_filesystem) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("header_load(%s) - filesystem_byte_read failed.", loader_result_to_str(ret));
        goto cleanup;
    }
    if(FILESYSTEM_SUCCESS != ret_filesystem) {
        ret = loader_result_convert_filesystem(ret_filesystem);
        ERROR_MESSAGE("header_load(%s) - filesystem_byte_read failed.", loader_result_to_str(ret));
        goto cleanup;
    }
    if(UGEO_HEADER_SIZE != read_bytes) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("header_load(%s) - filesystem_byte_read failed.", loader_result_to_str(ret));
        goto cleanup;
    }

    tmp_version = buffer_utils_le_uint16_t_get(header_buff);
    tmp_vertex_count = buffer_utils_le_uint32_t_get(header_buff + 2);
    if(1 != tmp_version) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("header_load(%s) - Invalid version.", loader_result_to_str(ret));
        goto cleanup;
    }
    if(0 == tmp_vertex_count || 0 != (tmp_vertex_count % 3)) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("header_load(%s) - Invalid vertex count.", loader_result_to_str(ret));
        goto cleanup;
    }

    out_header_->version = tmp_version;
    out_header_->vertex_count = tmp_vertex_count;

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}

static loader_result_t vertex_v1_load(filesystem_t* filesystem_, size_t vertex_count_, point_normal_vertex_t* out_vertices_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    filesystem_result_t ret_filesystem = FILESYSTEM_INVALID_ARGUMENT;

    point_normal_vertex_t tmp_vertex = { 0 };
    size_t read_size = 0;
    char buffer[UGEO_V1_VERTEX_SIZE] = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(filesystem_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertices_, ret, LOADER_INVALID_ARGUMENT);
    if(0 == vertex_count_) {
        ret = LOADER_INVALID_ARGUMENT;
        ERROR_MESSAGE("vertex_v1_load(%s) - Provided vertex_count_ is not valid.", loader_result_to_str(ret));
        goto cleanup;
    }

    for(size_t i = 0; i != vertex_count_; ++i) {
        ret_filesystem = filesystem_byte_read(filesystem_, UGEO_V1_VERTEX_SIZE, &read_size, buffer);
        if(FILESYSTEM_EOF == ret_filesystem) {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("vertex_v1_load(%s) - filesystem_byte_read failed.", loader_result_to_str(ret));
            goto cleanup;
        }
        if(FILESYSTEM_SUCCESS != ret_filesystem) {
            ret = loader_result_convert_filesystem(ret_filesystem);
            ERROR_MESSAGE("vertex_v1_load(%s) - filesystem_byte_read failed. vertex count = %zu.", loader_result_to_str(ret), i);
            goto cleanup;
        }
        if(UGEO_V1_VERTEX_SIZE != read_size) {
            ret = LOADER_FILE_READ_ERROR;
            ERROR_MESSAGE("vertex_v1_load(%s) - filesystem_byte_read failed. vertex count = %zu.", loader_result_to_str(ret), i);
            goto cleanup;
        }
        ret = vertex_v1_decode(buffer, &tmp_vertex);
        if(LOADER_SUCCESS != ret) {
            ERROR_MESSAGE("vertex_v1_load(%s) - vertex_decode failed.", loader_result_to_str(ret));
            goto cleanup;
        }
        if(!point_normal_vertex_is_valid(&tmp_vertex)) {
            ret = LOADER_UNSUPPORTED_FILE;
            ERROR_MESSAGE("vertex_v1_load(%s) - vertex value is not valid.", loader_result_to_str(ret));
            goto cleanup;
        }
        out_vertices_[i] = tmp_vertex;
    }

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}

static loader_result_t vertex_v1_decode(char* buff_, point_normal_vertex_t* out_vertex_) {
    loader_result_t ret = LOADER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(buff_, ret, LOADER_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertex_, ret, LOADER_INVALID_ARGUMENT);

    out_vertex_->position.elem[0] = buffer_utils_le_float_get(buff_);
    out_vertex_->position.elem[1] = buffer_utils_le_float_get(buff_ + sizeof(float));
    out_vertex_->position.elem[2] = buffer_utils_le_float_get(buff_ + (sizeof(float) * 2));

    out_vertex_->normal.elem[0] = buffer_utils_le_int8_t_get(buff_ + 12);
    out_vertex_->normal.elem[1] = buffer_utils_le_int8_t_get(buff_ + 12 + sizeof(int8_t));
    out_vertex_->normal.elem[2] = buffer_utils_le_int8_t_get(buff_ + 12 + (sizeof(int8_t) * 2));
    out_vertex_->normal.elem[3] = buffer_utils_le_int8_t_get(buff_ + 12 + (sizeof(int8_t) * 3));

    if(0 != out_vertex_->normal.elem[3]) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("vertex_v1_decode(%s) - normal.elem[3] must be zero.", loader_result_to_str(ret));
        goto cleanup;
    }
    if(INT8_MIN == out_vertex_->normal.elem[0] || INT8_MIN == out_vertex_->normal.elem[1] || INT8_MIN == out_vertex_->normal.elem[2]) {
        ret = LOADER_UNSUPPORTED_FILE;
        ERROR_MESSAGE("vertex_v1_decode(%s) - Invalid normal component.", loader_result_to_str(ret));
        goto cleanup;
    }

    ret = LOADER_SUCCESS;

cleanup:
    return ret;
}
