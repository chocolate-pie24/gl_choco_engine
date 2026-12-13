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
#include "engine/systems/renderer/resources/geometries/untextured_mesh_geometry.h"

/*
 * geometry_conversion_untextured_mesh_geometry_to_aabb_3d Validation Policy
 *
 * - src_geometry_およびdst_geometry_のpointer existenceは、
 *   source accessおよびpublic output contractに必要なchecked preconditionとして
 *   RELEASE_BUILDを含む全BUILDで検証する。
 *
 * - 本operationはUntextured Mesh GeometryからAABB 3Dへのrepresentation変換を仲介するbridgeであり、
 *   Untextured Mesh GeometryおよびAABB 3D固有のsemantic validityを自身では定義しない。
 *
 * - source geometryから変換に必要なvertex array viewを取得する処理は、
 *   untextured_mesh_geometry_vertices_get()へ委譲する。
 * - src_geometry_のcanonical validityおよびverticesとvertex_countのrelationに関する
 *   validationはUntextured Mesh Geometry moduleの責務とし、
 *   Geometry Conversion側ではuntextured_mesh_geometry_is_valid()を重複して実行しない。
 * - untextured_mesh_geometry_vertices_get()から返されたGeometry resultはそのまま伝播する。
 *
 * - Untextured Mesh Geometryから取得したpoint_normal_vertex_t arrayを
 *   AABB 3D representationへ変換する処理は、
 *   aabb_3d_initialize_from_point_normal_vertices()へ委譲する。
 * - vertex elementおよびvertex arrayから有効なAABBを構築できるかというsemantic validationは
 *   AABB 3D moduleの責務とし、Geometry Conversion側では
 *   point_normal_vertex_tまたはAABB固有のsemantic validationを重複して実行しない。
 * - aabb_3d_initialize_from_point_normal_vertices()から返されたresultは
 *   Geometry resultへ変換して伝播する。
 *
 * - 本operationはexternal dataをtrusted internal representationへ昇格させる
 *   trust boundaryとして扱わない。
 * - untextured_mesh_geometry_vertices_get()から取得したvertex array viewは、
 *   Untextured Mesh Geometry moduleのcontractに従ったtrusted internal representationとして扱う。
 *
 * - destination AABBはまずoperation-localなtmp_aabb_3dへ構築する。
 * - aabb_3d_initialize_from_point_normal_vertices()が成功した場合のみ、
 *   tmp_aabb_3dをdst_geometry_へcopyしてoutputをcommitする。
 * - conversion途中で失敗した場合はdst_geometry_を変更しない。
 *
 * - 本operationはsource geometryおよびそのowned resourceを変更せず、
 *   ownership relationも変更しない。
 * - destination semantic ownerによるconstruction結果をそのままcommitするため、
 *   Geometry Conversion module独自のPostcondition validationは行わない。
 *
 * AI支援:
 * - 本セクションはChatGPTを用いて草案を作成し、
 *   プロジェクト作成者が実装との整合性を確認・修正した。
 * - 実装コードはプロジェクト作成者が作成した。
 */
geometry_result_t geometry_conversion_untextured_mesh_geometry_to_aabb_3d(const untextured_mesh_geometry_t* src_geometry_, aabb_3d_t* dst_geometry_) {
    geometry_result_t ret = GEOMETRY_INVALID_ARGUMENT;

    aabb_3d_result_t ret_aabb_3d = AABB_3D_INVALID_ARGUMENT;

    size_t vertex_count = 0;
    aabb_3d_t tmp_aabb_3d = { 0 };
    const point_normal_vertex_t* tmp_vertices = NULL;

    // Preconditions.
    IF_ARG_NULL_GOTO_CLEANUP(src_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(dst_geometry_, ret, GEOMETRY_INVALID_ARGUMENT);

    // Prepare.
    ret = untextured_mesh_geometry_vertices_get(src_geometry_, &tmp_vertices, &vertex_count);
    if(GEOMETRY_SUCCESS != ret) {
        ERROR_MESSAGE("geometry_conversion_untextured_mesh_geometry_to_aabb_3d(%s) - untextured_mesh_geometry_vertices_get failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    ret_aabb_3d = aabb_3d_initialize_from_point_normal_vertices(tmp_vertices, vertex_count, &tmp_aabb_3d);
    if(AABB_3D_SUCCESS != ret_aabb_3d) {
        ret = geometry_result_convert_aabb_3d(ret_aabb_3d);
        ERROR_MESSAGE("geometry_conversion_untextured_mesh_geometry_to_aabb_3d(%s) - aabb_3d_initialize_from_point_normal_vertices failed.", geometry_result_to_str(ret));
        goto cleanup;
    }

    // Output.
    *dst_geometry_ = tmp_aabb_3d;

    ret = GEOMETRY_SUCCESS;

cleanup:
    return ret;
}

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
