// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/geometries/ui_text_mesh_geometry.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h> // for strlen

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/choco_math.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_err_utils.h"
#include "engine/systems/renderer/resources/fonts/core/font_types.h"
#include "engine/systems/renderer/resources/fonts/font_atlas_asset.h"

struct ui_text_mesh_geometry {
    size_t vertex_count;        /**< ui_text_mesh_geometryが所有する頂点数(頂点数は6の倍数) TODO: EBO導入で6の倍数の制約がなくなる */
    ui_text_vertex_t* vertices;      /**< ui_text_mesh_geometryが所有する頂点配列(三角形1 p1, p2, p3, 三角形2 p1, p2, p3) */
};

// NOTE: texts_[i]は空文字列を許可
// NOTE: positions_[i]は文字列先頭文字のGlyph Cellの左下を指定する
// TODO: 各種構造体データ型を整理してキャストをなくす
// TODO: font_atlas_のcanonical validatorを追加
geometry_result_t ui_text_mesh_geometry_create(size_t text_count_, const char* const* texts_, const vec2f_t* positions_, const font_atlas_asset_t* font_atlas_asset_, ui_text_mesh_geometry_t** out_geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    size_t len = 0;
    int32_t glyph_index = 0;
    int32_t column = 0;
    int32_t row = 0;
    int32_t cell_x = 0;
    int32_t cell_y = 0;
    int32_t top = 0;
    int32_t bottom = 0;
    int32_t right = 0;
    int32_t left = 0;
    float base_pos_x = 0.0f;
    float base_pos_y = 0.0f;

    size_t tmp = 0;
    size_t index = 0;
    size_t tmp_vertex_count = 0;
    size_t vertices_allocation_size = 0;
    ui_text_mesh_geometry_t* tmp_geometry = NULL;
    ui_text_vertex_t* tmp_vertices = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(texts_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(positions_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(font_atlas_asset_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_geometry_, ret, GEOMETRY_BAD_OPERATION);
    if(0 == text_count_) {
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - Provided text_count_ is not valid.", geometry_result_to_str(ret));
        goto cleanup;
    }

    ret_general_allocator = general_allocator_allocate(sizeof(ui_text_mesh_geometry_t), GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_geometry);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    // 頂点配列リソース確保
    for(size_t i = 0; i != text_count_; ++i) {
        if(NULL == texts_[i]) {
            ret = GEOMETRY_INVALID_ARGUMENT;
            ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - Provided texts_[%zu] is not valid.", geometry_result_to_str(ret), i);
            goto cleanup;
        }
        len = strlen(texts_[i]);
        if(!size_mul_checked(len, 6, &tmp)) {
            ret = GEOMETRY_OVERFLOW;
            ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - Provided string[%zu] is not valid.", geometry_result_to_str(ret), i);
            goto cleanup;
        }
        if(!size_add_checked(tmp_vertex_count, tmp, &tmp_vertex_count)) {
            ret = GEOMETRY_OVERFLOW;
            ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - Vertex count overflow.", geometry_result_to_str(ret));
            goto cleanup;
        }
    }
    if(0 == tmp_vertex_count) { // 全文字列が空文字列
        ret = GEOMETRY_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - Provided texts_ is not valid(string empty).", geometry_result_to_str(ret));
        goto cleanup;
    }
    if(!size_mul_checked(sizeof(ui_text_vertex_t), tmp_vertex_count, &vertices_allocation_size)) {
        ret = GEOMETRY_OVERFLOW;
        ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - Vertex array size overflow.", geometry_result_to_str(ret));
        goto cleanup;
    }
    ret_general_allocator = general_allocator_allocate(vertices_allocation_size, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY, (void**)&tmp_vertices);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = geometry_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - general_allocator_allocate failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    index = 0;
    for(size_t i = 0; i != text_count_; ++i) {
        base_pos_x = positions_[i].elem[0];
        base_pos_y = positions_[i].elem[1];
        len = strlen(texts_[i]);
        for(size_t j = 0; j != len; ++j) {  // TODO: font atlasに文字から座標を計算するAPIを追加
            if((uint32_t)texts_[i][j] < font_atlas_asset_->first_character || (uint32_t)texts_[i][j] > font_atlas_asset_->last_character) {
                ret = GEOMETRY_INVALID_ARGUMENT;
                ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - Provided text_[%zu][%zu](%d) is not valid.", geometry_result_to_str(ret), i, j, (int32_t)texts_[i][j]);
                goto cleanup;
            }
            // font atlasはASCIIコード順に並んでいる
            glyph_index = (int32_t)texts_[i][j] - (int32_t)font_atlas_asset_->first_character;
            column = glyph_index % (int32_t)font_atlas_asset_->atlas_columns;
            row = glyph_index / (int32_t)font_atlas_asset_->atlas_columns;
            cell_x = column * font_atlas_asset_->cell_width;    // Glyph左上座標x
            cell_y = row * font_atlas_asset_->cell_height;      // Glyph左上座標y

            // Glyph Cellの四隅の座標
            left = cell_x;
            right = cell_x + font_atlas_asset_->cell_width;

            top = cell_y;
            bottom = cell_y + font_atlas_asset_->cell_height;

            tmp_vertices[index].position = vec2f_initialize(base_pos_x, base_pos_y);
            tmp_vertices[index].tex_coord = vec2u16_initialize((uint16_t)left, (uint16_t)bottom);

            tmp_vertices[index + 1].position = vec2f_initialize(base_pos_x, base_pos_y + (float)font_atlas_asset_->cell_height);
            tmp_vertices[index + 1].tex_coord = vec2u16_initialize((uint16_t)left, (uint16_t)top);

            tmp_vertices[index + 2].position = vec2f_initialize(base_pos_x + (float)font_atlas_asset_->cell_width, base_pos_y + (float)font_atlas_asset_->cell_height);
            tmp_vertices[index + 2].tex_coord = vec2u16_initialize((uint16_t)right, (uint16_t)top);

            tmp_vertices[index + 3].position = vec2f_initialize(base_pos_x, base_pos_y);
            tmp_vertices[index + 3].tex_coord = vec2u16_initialize((uint16_t)left, (uint16_t)bottom);

            tmp_vertices[index + 4].position = vec2f_initialize(base_pos_x + (float)font_atlas_asset_->cell_width, base_pos_y + (float)font_atlas_asset_->cell_height);
            tmp_vertices[index + 4].tex_coord = vec2u16_initialize((uint16_t)right, (uint16_t)top);

            tmp_vertices[index + 5].position = vec2f_initialize(base_pos_x + (float)font_atlas_asset_->cell_width, base_pos_y);
            tmp_vertices[index + 5].tex_coord = vec2u16_initialize((uint16_t)right, (uint16_t)bottom);

            index += 6;
            base_pos_x += (float)font_atlas_asset_->advance_x;
        }
    }

    tmp_geometry->vertex_count = tmp_vertex_count;
    tmp_geometry->vertices = tmp_vertices;
    tmp_vertices = NULL;

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_text_mesh_geometry_is_valid(tmp_geometry)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_text_mesh_geometry_create(%s) - Result validation failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_geometry_ = tmp_geometry;
    tmp_geometry = NULL;

    ret = GEOMETRY_SUCCESS;

cleanup:
    if(GEOMETRY_DATA_CORRUPTED == ret || GEOMETRY_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_vertices) {
        general_allocator_free((void**)&tmp_vertices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    if(NULL != tmp_geometry) {
        general_allocator_free((void**)&tmp_geometry, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    }
    return ret;
}

void ui_text_mesh_geometry_destroy(ui_text_mesh_geometry_t** geometry_) {
    if(NULL == geometry_ || NULL == *geometry_) {
        return;
    }
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_text_mesh_geometry_is_valid(*geometry_)) {
        ERROR_MESSAGE("ui_text_mesh_geometry_destroy(%s) - Precondition validation failed.", geometry_result_to_str(GEOMETRY_DATA_CORRUPTED));
        return;
    }
#endif
    general_allocator_free((void**)&(*geometry_)->vertices, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
    general_allocator_free((void**)geometry_, GENERAL_ALLOCATOR_MEMORY_TAG_GEOMETRY);
}

geometry_result_t ui_text_mesh_geometry_vertices_get(const ui_text_mesh_geometry_t* geometry_, const ui_text_vertex_t** out_vertices_, size_t* out_vertex_count_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertices_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_vertices_, ret, GEOMETRY_BAD_OPERATION);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertex_count_, ret, GEOMETRY_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_text_mesh_geometry_is_valid(geometry_)) {
        ret = GEOMETRY_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_text_mesh_geometry_vertices_get(%s) - Precondition validation failed.", geometry_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_vertices_ = geometry_->vertices;
    *out_vertex_count_ = geometry_->vertex_count;

    return GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

bool ui_text_mesh_geometry_is_valid(const ui_text_mesh_geometry_t* geometry_) {
    size_t allocation_size = 0;

    if(NULL == geometry_) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(geometry_)) {
        return false;
    }
    if(0 == geometry_->vertex_count || 0 != (geometry_->vertex_count % 6)) {
        return false;
    }
    if(!size_mul_checked(geometry_->vertex_count, sizeof(ui_text_vertex_t), &allocation_size)) {
        return false;
    }
    if(NULL == geometry_->vertices) {
        return false;
    }
    if(!general_allocator_ptr_is_allocated(geometry_->vertices)) {
        return false;
    }
    return true;
}
