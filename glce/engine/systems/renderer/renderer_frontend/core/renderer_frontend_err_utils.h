// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#ifndef GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_CORE_RENDERER_FRONTEND_ERR_UTILS_H
#define GLCE_ENGINE_SYSTEMS_RENDERER_RENDERER_FRONTEND_CORE_RENDERER_FRONTEND_ERR_UTILS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"
#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/io_utils/fs_path.h"

#include "engine/containers/choco_string.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/textures/texture_resource.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/shaders/core/shader_resource_types.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

#include "engine/systems/renderer/render_packet/core/render_packet_types.h"

const char* renderer_frontend_result_to_str(renderer_frontend_result_t result_);

renderer_frontend_result_t renderer_frontend_result_convert_general_allocator(general_allocator_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_subsystem_allocator(subsystem_allocator_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_renderer_backend(renderer_backend_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_resource_registry(resource_registry_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_resource_pipeline(resource_pipeline_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_buffer_manager(buffer_manager_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_fs_path(fs_path_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_shader(shader_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_geometry(geometry_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_render_packet(render_packet_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_texture(texture_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_loader(loader_result_t result_);
renderer_frontend_result_t renderer_frontend_result_convert_choco_string(choco_string_result_t result_);

#ifdef __cplusplus
}
#endif
#endif
