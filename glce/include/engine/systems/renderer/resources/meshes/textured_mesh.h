// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_MESHES_TEXTURED_MESH_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_MESHES_TEXTURED_MESH_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

typedef struct textured_mesh_config {
    // TODO: file import対応後に復元
    // const char* geometry_subdirectory;  // assetsからの相対パス
    // const char* geometry_resource_name;
    // const char* geometry_extension;

    const char* material_subdirectory;  // assetsからの相対パス
    const char* material_resource_name;
    const char* material_extension;
} textured_mesh_config_t;

typedef struct textured_mesh {
    uint16_t geometry_id;
    uint16_t phong_material_id;
    uint16_t diffuse_texture_id;
    uint16_t specular_texture_id;
    uint16_t normal_texture_id;
} textured_mesh_t;

#ifdef __cplusplus
}
#endif
#endif
