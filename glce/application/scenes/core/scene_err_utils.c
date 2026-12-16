// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "application/scenes/core/scene_err_utils.h"

#include "engine/base/choco_macros.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/meshes/core/mesh_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

#include "application/model_framework/core/model_framework_types.h"

#include "application/scenes/core/scene_types.h"

const char* scene_result_to_str(scene_result_t result_) {
    switch(result_) {
    case SCENE_SUCCESS:
        return STRINGIFY(SCENE_SUCCESS);
    case SCENE_NO_MEMORY:
        return STRINGIFY(SCENE_NO_MEMORY);
    case SCENE_RUNTIME_ERROR:
        return STRINGIFY(SCENE_RUNTIME_ERROR);
    case SCENE_INVALID_ARGUMENT:
        return STRINGIFY(SCENE_INVALID_ARGUMENT);
    case SCENE_DATA_CORRUPTED:
        return STRINGIFY(SCENE_DATA_CORRUPTED);
    case SCENE_BAD_OPERATION:
        return STRINGIFY(SCENE_BAD_OPERATION);
    case SCENE_OVERFLOW:
        return STRINGIFY(SCENE_OVERFLOW);
    case SCENE_LIMIT_EXCEEDED:
        return STRINGIFY(SCENE_LIMIT_EXCEEDED);
    case SCENE_UNDEFINED_ERROR:
        return STRINGIFY(SCENE_UNDEFINED_ERROR);
    default:
        return STRINGIFY(SCENE_UNDEFINED_ERROR);
    }
}

scene_result_t scene_result_convert_model_framework(model_framework_result_t result_) {
    switch(result_) {
    case MODEL_FRAMEWORK_SUCCESS:
        return SCENE_SUCCESS;
    case MODEL_FRAMEWORK_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case MODEL_FRAMEWORK_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case MODEL_FRAMEWORK_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case MODEL_FRAMEWORK_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    case MODEL_FRAMEWORK_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case MODEL_FRAMEWORK_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case MODEL_FRAMEWORK_OVERFLOW:
        return SCENE_OVERFLOW;
    case MODEL_FRAMEWORK_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_general_allocator(general_allocator_result_t result_) {
    switch(result_) {
    case GENERAL_ALLOCATOR_SUCCESS:
        return SCENE_SUCCESS;
    case GENERAL_ALLOCATOR_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case GENERAL_ALLOCATOR_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case GENERAL_ALLOCATOR_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case GENERAL_ALLOCATOR_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case GENERAL_ALLOCATOR_OVERFLOW:
        return SCENE_OVERFLOW;
    case GENERAL_ALLOCATOR_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    case GENERAL_ALLOCATOR_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_mesh(mesh_result_t result_) {
    switch(result_) {
    case MESH_SUCCESS:
        return SCENE_SUCCESS;
    case MESH_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case MESH_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case MESH_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case MESH_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case MESH_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case MESH_OVERFLOW:
        return SCENE_OVERFLOW;
    case MESH_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    case MESH_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_geometry(geometry_result_t result_) {
    switch(result_) {
    case GEOMETRY_SUCCESS:
        return SCENE_SUCCESS;
    case GEOMETRY_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case GEOMETRY_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case GEOMETRY_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case GEOMETRY_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case GEOMETRY_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case GEOMETRY_OVERFLOW:
        return SCENE_OVERFLOW;
    case GEOMETRY_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    case GEOMETRY_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_renderer_frontend(renderer_frontend_result_t result_) {
    switch(result_) {
    case RENDERER_FRONTEND_SUCCESS:
        return SCENE_SUCCESS;
    case RENDERER_FRONTEND_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case RENDERER_FRONTEND_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case RENDERER_FRONTEND_OVERFLOW:
        return SCENE_OVERFLOW;
    case RENDERER_FRONTEND_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case RENDERER_FRONTEND_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case RENDERER_FRONTEND_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case RENDERER_FRONTEND_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    case RENDERER_FRONTEND_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_render_packet(render_packet_result_t result_) {
    switch(result_) {
    case RENDER_PACKET_SUCCESS:
        return SCENE_SUCCESS;
    case RENDER_PACKET_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case RENDER_PACKET_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case RENDER_PACKET_OVERFLOW:
        return SCENE_OVERFLOW;
    case RENDER_PACKET_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case RENDER_PACKET_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case RENDER_PACKET_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case RENDER_PACKET_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    case RENDER_PACKET_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_camera(camera_result_t result_) {
    switch(result_) {
    case CAMERA_SUCCESS:
        return SCENE_SUCCESS;
    case CAMERA_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case CAMERA_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case CAMERA_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case CAMERA_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    case CAMERA_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case CAMERA_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case CAMERA_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_light(light_result_t result_) {
    switch(result_) {
    case LIGHT_SUCCESS:
        return SCENE_SUCCESS;
    case LIGHT_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case LIGHT_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case LIGHT_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case LIGHT_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case LIGHT_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_choco_string(choco_string_result_t result_) {
    switch(result_) {
    case CHOCO_STRING_SUCCESS:
        return SCENE_SUCCESS;
    case CHOCO_STRING_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case CHOCO_STRING_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case CHOCO_STRING_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case CHOCO_STRING_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case CHOCO_STRING_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case CHOCO_STRING_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    case CHOCO_STRING_OVERFLOW:
        return SCENE_OVERFLOW;
    case CHOCO_STRING_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}

scene_result_t scene_result_convert_resource_pipeline(resource_pipeline_result_t result_) {
    switch(result_) {
    case RESOURCE_PIPELINE_SUCCESS:
        return SCENE_SUCCESS;
    case RESOURCE_PIPELINE_NO_MEMORY:
        return SCENE_NO_MEMORY;
    case RESOURCE_PIPELINE_RUNTIME_ERROR:
        return SCENE_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_INVALID_ARGUMENT:
        return SCENE_INVALID_ARGUMENT;
    case RESOURCE_PIPELINE_DATA_CORRUPTED:
        return SCENE_DATA_CORRUPTED;
    case RESOURCE_PIPELINE_BAD_OPERATION:
        return SCENE_BAD_OPERATION;
    case RESOURCE_PIPELINE_OVERFLOW:
        return SCENE_OVERFLOW;
    case RESOURCE_PIPELINE_LIMIT_EXCEEDED:
        return SCENE_LIMIT_EXCEEDED;
    case RESOURCE_PIPELINE_FILE_OPEN_ERROR:
        return SCENE_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_FILE_READ_ERROR:
        return SCENE_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_UNSUPPORTED_FILE:
        return SCENE_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_UNDEFINED_ERROR:
        return SCENE_UNDEFINED_ERROR;
    default:
        return SCENE_UNDEFINED_ERROR;
    }
}
