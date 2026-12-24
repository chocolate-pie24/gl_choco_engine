// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_MESHES_CORE_MESH_TYPES_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RESOURCES_MESHES_CORE_MESH_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/containers/choco_string.h"
#include "engine/containers/ring_queue.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/meshes/core/mesh_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

#include "application/model_framework/core/model_framework_types.h"

const char* model_framework_result_to_str(model_framework_result_t result_);

model_framework_result_t model_framework_result_convert_choco_string(choco_string_result_t result_);

model_framework_result_t model_framework_result_convert_general_allocator(general_allocator_result_t result_);

model_framework_result_t model_framework_result_convert_ring_queue(ring_queue_result_t result_);

model_framework_result_t model_framework_result_convert_renderer_frontend(renderer_frontend_result_t result_);

model_framework_result_t model_framework_result_convert_mesh(mesh_result_t result_);

model_framework_result_t model_framework_result_convert_geometry(geometry_result_t result_);

model_framework_result_t model_framework_result_convert_resource_pipeline(resource_pipeline_result_t result_);

#ifdef __cplusplus
}
#endif
#endif
