// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_err_utils.h"

#include "engine/base/choco_macros.h"

#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_types.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"

const char* renderer_frontend_result_to_str(renderer_frontend_result_t result_) {
    switch(result_) {
    case RENDERER_FRONTEND_SUCCESS:
        return STRINGIFY(RENDERER_FRONTEND_SUCCESS);
    case RENDERER_FRONTEND_INVALID_ARGUMENT:
        return STRINGIFY(RENDERER_FRONTEND_INVALID_ARGUMENT);
    case RENDERER_FRONTEND_RUNTIME_ERROR:
        return STRINGIFY(RENDERER_FRONTEND_RUNTIME_ERROR);
    case RENDERER_FRONTEND_OVERFLOW:
        return STRINGIFY(RENDERER_FRONTEND_OVERFLOW);
    case RENDERER_FRONTEND_BAD_OPERATION:
        return STRINGIFY(RENDERER_FRONTEND_BAD_OPERATION);
    case RENDERER_FRONTEND_DATA_CORRUPTED:
        return STRINGIFY(RENDERER_FRONTEND_DATA_CORRUPTED);
    case RENDERER_FRONTEND_NO_MEMORY:
        return STRINGIFY(RENDERER_FRONTEND_NO_MEMORY);
    case RENDERER_FRONTEND_LIMIT_EXCEEDED:
        return STRINGIFY(RENDERER_FRONTEND_LIMIT_EXCEEDED);
    case RENDERER_FRONTEND_UNDEFINED_ERROR:
        return STRINGIFY(RENDERER_FRONTEND_UNDEFINED_ERROR);
    default:
        return STRINGIFY(RENDERER_FRONTEND_UNDEFINED_ERROR);
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_general_allocator(general_allocator_result_t result_) {
    switch(result_) {
    case GENERAL_ALLOCATOR_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case GENERAL_ALLOCATOR_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case GENERAL_ALLOCATOR_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case GENERAL_ALLOCATOR_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case GENERAL_ALLOCATOR_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case GENERAL_ALLOCATOR_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case GENERAL_ALLOCATOR_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case GENERAL_ALLOCATOR_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_subsystem_allocator(subsystem_allocator_result_t result_) {
    switch(result_) {
    case SUBSYSTEM_ALLOCATOR_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case SUBSYSTEM_ALLOCATOR_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case SUBSYSTEM_ALLOCATOR_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case SUBSYSTEM_ALLOCATOR_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case SUBSYSTEM_ALLOCATOR_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case SUBSYSTEM_ALLOCATOR_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case SUBSYSTEM_ALLOCATOR_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_renderer_backend(renderer_backend_result_t result_) {
    switch(result_) {
    case RENDERER_BACKEND_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case RENDERER_BACKEND_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case RENDERER_BACKEND_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RENDERER_BACKEND_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case RENDERER_BACKEND_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case RENDERER_BACKEND_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case RENDERER_BACKEND_DATA_CORRUPTED:
            return RENDERER_FRONTEND_DATA_CORRUPTED;
    case RENDERER_BACKEND_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case RENDERER_BACKEND_SHADER_COMPILE_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RENDERER_BACKEND_SHADER_LINK_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RENDERER_BACKEND_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_resource_registry(resource_registry_result_t result_) {
    switch(result_) {
    case RESOURCE_REGISTRY_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case RESOURCE_REGISTRY_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case RESOURCE_REGISTRY_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RESOURCE_REGISTRY_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case RESOURCE_REGISTRY_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case RESOURCE_REGISTRY_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case RESOURCE_REGISTRY_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case RESOURCE_REGISTRY_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case RESOURCE_REGISTRY_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_resource_pipeline(resource_pipeline_result_t result_) {
    switch(result_) {
    case RESOURCE_PIPELINE_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case RESOURCE_PIPELINE_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case RESOURCE_PIPELINE_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case RESOURCE_PIPELINE_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case RESOURCE_PIPELINE_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case RESOURCE_PIPELINE_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case RESOURCE_PIPELINE_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case RESOURCE_PIPELINE_FILE_OPEN_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_FILE_READ_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_UNSUPPORTED_FILE:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RESOURCE_PIPELINE_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_buffer_manager(buffer_manager_result_t result_) {
    switch(result_) {
    case BUFFER_MANAGER_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case BUFFER_MANAGER_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case BUFFER_MANAGER_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case BUFFER_MANAGER_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case BUFFER_MANAGER_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case BUFFER_MANAGER_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case BUFFER_MANAGER_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case BUFFER_MANAGER_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case BUFFER_MANAGER_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_fs_path(fs_path_result_t result_) {
    switch(result_) {
    case FS_PATH_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case FS_PATH_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case FS_PATH_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case FS_PATH_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case FS_PATH_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case FS_PATH_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case FS_PATH_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case FS_PATH_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case FS_PATH_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_shader(shader_result_t result_) {
    switch(result_) {
    case SHADER_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case SHADER_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case SHADER_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case SHADER_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case SHADER_COMPILE_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case SHADER_LINK_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case SHADER_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case SHADER_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case SHADER_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case SHADER_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case SHADER_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_geometry(geometry_result_t result_) {
    switch(result_) {
    case GEOMETRY_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case GEOMETRY_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case GEOMETRY_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case GEOMETRY_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case GEOMETRY_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case GEOMETRY_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case GEOMETRY_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case GEOMETRY_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case GEOMETRY_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_render_packet(render_packet_result_t result_) {
    switch(result_) {
    case RENDER_PACKET_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case RENDER_PACKET_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case RENDER_PACKET_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case RENDER_PACKET_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case RENDER_PACKET_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case RENDER_PACKET_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case RENDER_PACKET_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case RENDER_PACKET_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case RENDER_PACKET_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_texture(texture_result_t result_) {
    switch(result_) {
    case TEXTURE_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case TEXTURE_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case TEXTURE_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case TEXTURE_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case TEXTURE_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case TEXTURE_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case TEXTURE_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case TEXTURE_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case TEXTURE_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_loader(loader_result_t result_) {
    switch(result_) {
    case LOADER_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case LOADER_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case LOADER_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case LOADER_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case LOADER_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case LOADER_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case LOADER_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case LOADER_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    case LOADER_FILE_OPEN_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case LOADER_FILE_READ_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case LOADER_UNSUPPORTED_FILE:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case LOADER_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}

renderer_frontend_result_t renderer_frontend_result_convert_choco_string(choco_string_result_t result_) {
    switch(result_) {
    case CHOCO_STRING_SUCCESS:
        return RENDERER_FRONTEND_SUCCESS;
    case CHOCO_STRING_DATA_CORRUPTED:
        return RENDERER_FRONTEND_DATA_CORRUPTED;
    case CHOCO_STRING_BAD_OPERATION:
        return RENDERER_FRONTEND_BAD_OPERATION;
    case CHOCO_STRING_NO_MEMORY:
        return RENDERER_FRONTEND_NO_MEMORY;
    case CHOCO_STRING_INVALID_ARGUMENT:
        return RENDERER_FRONTEND_INVALID_ARGUMENT;
    case CHOCO_STRING_RUNTIME_ERROR:
        return RENDERER_FRONTEND_RUNTIME_ERROR;
    case CHOCO_STRING_UNDEFINED_ERROR:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    case CHOCO_STRING_OVERFLOW:
        return RENDERER_FRONTEND_OVERFLOW;
    case CHOCO_STRING_LIMIT_EXCEEDED:
        return RENDERER_FRONTEND_LIMIT_EXCEEDED;
    default:
        return RENDERER_FRONTEND_UNDEFINED_ERROR;
    }
}
