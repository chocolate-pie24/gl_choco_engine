// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/model_3d/core/model_3d_err_utils.h"

#include "engine/base/choco_macros.h"

#include "engine/containers/choco_string.h"
#include "engine/containers/ring_queue.h"

#include "engine/io_utils/fs_path.h"
#include "engine/io_utils/fs_stream.h"
#include "engine/io_utils/glce_config_utility.h"

#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/meshes/core/mesh_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"

#include "engine/systems/renderer/render_packet/core/render_packet_types.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

#include "engine/model_3d/core/model_3d_types.h"

const char* model_3d_result_to_str(model_3d_result_t result_) {
    switch(result_) {
    case MODEL_3D_SUCCESS:
        return STRINGIFY(MODEL_3D_SUCCESS);
    case MODEL_3D_INVALID_ARGUMENT:
        return STRINGIFY(MODEL_3D_INVALID_ARGUMENT);
    case MODEL_3D_RUNTIME_ERROR:
        return STRINGIFY(MODEL_3D_RUNTIME_ERROR);
    case MODEL_3D_NO_MEMORY:
        return STRINGIFY(MODEL_3D_NO_MEMORY);
    case MODEL_3D_LIMIT_EXCEEDED:
        return STRINGIFY(MODEL_3D_LIMIT_EXCEEDED);
    case MODEL_3D_BAD_OPERATION:
        return STRINGIFY(MODEL_3D_BAD_OPERATION);
    case MODEL_3D_DATA_CORRUPTED:
        return STRINGIFY(MODEL_3D_DATA_CORRUPTED);
    case MODEL_3D_OVERFLOW:
        return STRINGIFY(MODEL_3D_OVERFLOW);
    case MODEL_3D_UNSUPPORTED_FILE:
        return STRINGIFY(MODEL_3D_UNSUPPORTED_FILE);
    case MODEL_3D_UNDEFINED_ERROR:
        return STRINGIFY(MODEL_3D_UNDEFINED_ERROR);
    default:
        return STRINGIFY(MODEL_3D_UNDEFINED_ERROR);
    }
}

model_3d_result_t model_3d_result_convert_choco_string(choco_string_result_t result_) {
    switch(result_) {
    case CHOCO_STRING_SUCCESS:
        return MODEL_3D_SUCCESS;
    case CHOCO_STRING_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case CHOCO_STRING_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case CHOCO_STRING_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case CHOCO_STRING_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case CHOCO_STRING_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case CHOCO_STRING_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    case CHOCO_STRING_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case CHOCO_STRING_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_general_allocator(general_allocator_result_t result_) {
    switch(result_) {
    case GENERAL_ALLOCATOR_SUCCESS:
        return MODEL_3D_SUCCESS;
    case GENERAL_ALLOCATOR_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case GENERAL_ALLOCATOR_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case GENERAL_ALLOCATOR_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case GENERAL_ALLOCATOR_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case GENERAL_ALLOCATOR_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case GENERAL_ALLOCATOR_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case GENERAL_ALLOCATOR_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_ring_queue(ring_queue_result_t result_) {
    switch(result_) {
    case RING_QUEUE_SUCCESS:
        return MODEL_3D_SUCCESS;
    case RING_QUEUE_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case RING_QUEUE_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case RING_QUEUE_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case RING_QUEUE_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case RING_QUEUE_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case RING_QUEUE_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case RING_QUEUE_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case RING_QUEUE_EMPTY:
        return MODEL_3D_RUNTIME_ERROR;
    case RING_QUEUE_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_renderer_frontend(renderer_frontend_result_t result_) {
    switch(result_) {
    case RENDERER_FRONTEND_SUCCESS:
        return MODEL_3D_SUCCESS;
    case RENDERER_FRONTEND_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case RENDERER_FRONTEND_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case RENDERER_FRONTEND_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case RENDERER_FRONTEND_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case RENDERER_FRONTEND_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case RENDERER_FRONTEND_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case RENDERER_FRONTEND_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case RENDERER_FRONTEND_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_mesh(mesh_result_t result_) {
    switch(result_) {
    case MESH_SUCCESS:
        return MODEL_3D_SUCCESS;
    case MESH_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case MESH_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case MESH_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case MESH_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case MESH_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case MESH_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case MESH_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case MESH_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_geometry(geometry_result_t result_) {
    switch(result_) {
    case GEOMETRY_SUCCESS:
        return MODEL_3D_SUCCESS;
    case GEOMETRY_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case GEOMETRY_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case GEOMETRY_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case GEOMETRY_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case GEOMETRY_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case GEOMETRY_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case GEOMETRY_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case GEOMETRY_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_resource_pipeline(resource_pipeline_result_t result_) {
    switch(result_) {
    case RESOURCE_PIPELINE_SUCCESS:
        return MODEL_3D_SUCCESS;
    case RESOURCE_PIPELINE_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case RESOURCE_PIPELINE_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case RESOURCE_PIPELINE_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case RESOURCE_PIPELINE_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case RESOURCE_PIPELINE_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case RESOURCE_PIPELINE_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case RESOURCE_PIPELINE_FILE_OPEN_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_FILE_READ_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_UNSUPPORTED_FILE:
        return MODEL_3D_UNSUPPORTED_FILE;
    case RESOURCE_PIPELINE_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_fs_stream(fs_stream_result_t result_) {
    switch(result_) {
    case FS_STREAM_SUCCESS:
        return MODEL_3D_SUCCESS;
    case FS_STREAM_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case FS_STREAM_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case FS_STREAM_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case FS_STREAM_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case FS_STREAM_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case FS_STREAM_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case FS_STREAM_FILE_OPEN_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case FS_STREAM_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case FS_STREAM_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    case FS_STREAM_EOF:
        return MODEL_3D_RUNTIME_ERROR;  // これは個別に処理する必要があるがとりあえずRUNTIME_ERRORに変換する
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_fs_path(fs_path_result_t result_) {
    switch(result_) {
    case FS_PATH_SUCCESS:
        return MODEL_3D_SUCCESS;
    case FS_PATH_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case FS_PATH_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case FS_PATH_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case FS_PATH_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case FS_PATH_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case FS_PATH_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case FS_PATH_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case FS_PATH_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_glce_config_utility(glce_config_utility_result_t result_) {
    switch(result_) {
    case GLCE_CONFIG_UTILITY_SUCCESS:
        return MODEL_3D_SUCCESS;
    case GLCE_CONFIG_UTILITY_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case GLCE_CONFIG_UTILITY_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case GLCE_CONFIG_UTILITY_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    case GLCE_CONFIG_UTILITY_UNSUPPORTED_FORMAT:
        return MODEL_3D_UNSUPPORTED_FILE;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}

model_3d_result_t model_3d_result_convert_render_packet(render_packet_result_t result_) {
    switch(result_) {
    case RENDER_PACKET_SUCCESS:
        return MODEL_3D_SUCCESS;
    case RENDER_PACKET_INVALID_ARGUMENT:
        return MODEL_3D_INVALID_ARGUMENT;
    case RENDER_PACKET_RUNTIME_ERROR:
        return MODEL_3D_RUNTIME_ERROR;
    case RENDER_PACKET_OVERFLOW:
        return MODEL_3D_OVERFLOW;
    case RENDER_PACKET_BAD_OPERATION:
        return MODEL_3D_BAD_OPERATION;
    case RENDER_PACKET_DATA_CORRUPTED:
        return MODEL_3D_DATA_CORRUPTED;
    case RENDER_PACKET_NO_MEMORY:
        return MODEL_3D_NO_MEMORY;
    case RENDER_PACKET_LIMIT_EXCEEDED:
        return MODEL_3D_LIMIT_EXCEEDED;
    case RENDER_PACKET_UNDEFINED_ERROR:
        return MODEL_3D_UNDEFINED_ERROR;
    default:
        return MODEL_3D_UNDEFINED_ERROR;
    }
}
