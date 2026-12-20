// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_UI_MESH_RESOURCE_OPERATION_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_MESH_RESOURCE_OPERATIONS_UI_MESH_RESOURCE_OPERATION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

typedef struct renderer_frontend renderer_frontend_t;

typedef struct ui_geometry_import_config ui_geometry_import_config_t;
typedef struct texture_import_config texture_import_config_t;
typedef struct ui_mesh ui_mesh_t;

renderer_frontend_result_t renderer_frontend_ui_mesh_import_or_acquire(renderer_frontend_t* renderer_frontend_, const ui_geometry_import_config_t* geometry_config_, const texture_import_config_t* texture_config_, ui_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_ui_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* geometry_resource_name_, const char* texture_resource_name_, ui_mesh_t* out_mesh_);

renderer_frontend_result_t renderer_frontend_ui_mesh_release(renderer_frontend_t* renderer_frontend_, const ui_mesh_t* mesh_);

#ifdef __cplusplus
}
#endif
#endif
