// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/geometries/conversion/geometry_conversion.h"

#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/linmath.h"

#include "engine/core/geometry_primitive/aabb_3d.h"
#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_err_utils.h"

geometry_result_t geometry_conversion_aabb_3d_to_line_vertices(const aabb_3d_t* src_aabb_, vec4u8_t color_, line_vertex_t dst_vertices_[AABB_LINE_VERTEX_COUNT]) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    aabb_3d_result_t ret_aabb_3d = AABB_3D_INVALID_ARGUMENT;

    vec3f_t aabb_vertices[8] = { 0 };
    line_vertex_t tmp_vertices[AABB_LINE_VERTEX_COUNT] = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(src_aabb_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(dst_vertices_, ret, GEOMETRY_INVALID_ARGUMENT);

    ret_aabb_3d = aabb_3d_vertices_get(src_aabb_, aabb_vertices);
    if(AABB_3D_SUCCESS != ret_aabb_3d) {
        ret = geometry_result_convert_aabb_3d(ret_aabb_3d);
        ERROR_MESSAGE("geometry_conversion_aabb_3d_to_line_vertices(%s) - aabb_3d_vertices_get failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    tmp_vertices[0].position = aabb_vertices[0];  tmp_vertices[1].position = aabb_vertices[1]; // p0 - p1
    tmp_vertices[2].position = aabb_vertices[1];  tmp_vertices[3].position = aabb_vertices[2]; // p1 - p2
    tmp_vertices[4].position = aabb_vertices[2];  tmp_vertices[5].position = aabb_vertices[3]; // p2 - p3
    tmp_vertices[6].position = aabb_vertices[3];  tmp_vertices[7].position = aabb_vertices[0]; // p3 - p0

    tmp_vertices[8].position = aabb_vertices[0];  tmp_vertices[9].position = aabb_vertices[4]; // p0 - p4
    tmp_vertices[10].position = aabb_vertices[1]; tmp_vertices[11].position = aabb_vertices[5]; // p1 - p5
    tmp_vertices[12].position = aabb_vertices[2]; tmp_vertices[13].position = aabb_vertices[6]; // p2 - p6
    tmp_vertices[14].position = aabb_vertices[3]; tmp_vertices[15].position = aabb_vertices[7]; // p3 - p7

    tmp_vertices[16].position = aabb_vertices[4]; tmp_vertices[17].position = aabb_vertices[5]; // p4 - p5
    tmp_vertices[18].position = aabb_vertices[5]; tmp_vertices[19].position = aabb_vertices[6]; // p5 - p6
    tmp_vertices[20].position = aabb_vertices[6]; tmp_vertices[21].position = aabb_vertices[7]; // p6 - p7
    tmp_vertices[22].position = aabb_vertices[7]; tmp_vertices[23].position = aabb_vertices[4]; // p7 - p4
    for(size_t i = 0; i != AABB_LINE_VERTEX_COUNT; ++i) {
        tmp_vertices[i].color = color_;
    }

    for(size_t i = 0; i != AABB_LINE_VERTEX_COUNT; ++i) {
        dst_vertices_[i] = tmp_vertices[i];
    }

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}
