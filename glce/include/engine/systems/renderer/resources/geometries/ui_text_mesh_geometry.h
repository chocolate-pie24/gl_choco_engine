// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_GEOMETRIES_UI_TEXT_MESH_GEOMETRY_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_GEOMETRIES_UI_TEXT_MESH_GEOMETRY_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "engine/base/choco_math/math_types.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"

typedef struct ui_text_mesh_geometry ui_text_mesh_geometry_t;   /**< ui_mesh_geometryモジュール内部状態管理構造体 */

typedef struct font_atlas_asset font_atlas_asset_t;

geometry_result_t ui_text_mesh_geometry_create(size_t text_count_, const char* const* texts_, const vec2f_t* positions_, const font_atlas_asset_t* font_atlas_asset_, ui_text_mesh_geometry_t** out_geometry_);

void ui_text_mesh_geometry_destroy(ui_text_mesh_geometry_t** geometry_);

geometry_result_t ui_text_mesh_geometry_vertices_get(const ui_text_mesh_geometry_t* geometry_, const ui_text_vertex_t** out_vertices_, size_t* out_vertex_count_);

bool ui_text_mesh_geometry_is_valid(const ui_text_mesh_geometry_t* geometry_);

#ifdef __cplusplus
}
#endif
#endif
