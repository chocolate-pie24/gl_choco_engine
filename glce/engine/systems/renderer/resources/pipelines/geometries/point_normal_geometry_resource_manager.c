// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/pipelines/geometries/point_normal_geometry_resource_manager.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"
#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"
#include "engine/core/geometry_primitive/aabb_3d.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"
#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/stl_ascii_loader.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/point_normal_geometry.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"
#include "engine/systems/renderer/resources/registries/geometries/point_normal_geometry_registry.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_err_utils.h"

struct point_normal_geometry_resource_manager {
    point_normal_geometry_registry_t* registry;
    gpu_buffer_manager_t* vbo_manager;
};

resource_pipeline_result_t point_normal_geometry_resource_manager_create(const point_normal_geometry_resource_manager_config_t* config_, renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, point_normal_geometry_resource_manager_t** out_resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    point_normal_geometry_resource_manager_t* tmp_resource_manager = NULL;

    gpu_buffer_manager_config_t gpu_buffer_manager_config = { 0 };
    subsystem_allocator_rollback_point_t rollback_point = { 0 };
    size_t gpu_buffer_size = 0;
    bool rollback_point_created = false;

    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_resource_manager_, ret, RESOURCE_PIPELINE_BAD_OPERATION);
    if(0 == config_->triangle_capacity || 0 == config_->max_allocation_count || 0 == config_->max_geometry_count) {
        ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;
        ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - Provided config_ is not valid.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_subsystem_allocator = subsystem_allocator_rollback_point_get(allocator_, &rollback_point);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_pipeline_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - subsystem_allocator_rollback_point_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    rollback_point_created = true;

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(point_normal_geometry_resource_manager_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_resource_manager);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_pipeline_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - subsystem_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    // GPU Buffer Manager.
    if(!size_mul_checked(config_->triangle_capacity, sizeof(point_normal_vertex_t) * 3, &gpu_buffer_size)) {
        ret = RESOURCE_PIPELINE_OVERFLOW;
        ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - Point-Normal Geometry VBO overflow.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    gpu_buffer_manager_config.base_align = sizeof(point_normal_vertex_t);
    gpu_buffer_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    gpu_buffer_manager_config.max_allocation_count = config_->max_allocation_count;
    gpu_buffer_manager_config.gpu_buffer_size = gpu_buffer_size;
    ret_buffer_manager = gpu_buffer_manager_create(backend_context_, &gpu_buffer_manager_config, &tmp_resource_manager->vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - gpu_buffer_manager_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    // Point-Normal Geometry Registry.
    ret_resource_registry = point_normal_geometry_registry_create(config_->max_geometry_count, allocator_, &tmp_resource_manager->registry);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - point_normal_geometry_registry_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_resource_manager_is_valid(tmp_resource_manager)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - Result validation failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
#endif

    *out_resource_manager_ = tmp_resource_manager;
    tmp_resource_manager = NULL;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_resource_manager && NULL != tmp_resource_manager->registry) {
        ret_resource_registry = point_normal_geometry_registry_deinitialize(tmp_resource_manager->registry, tmp_resource_manager->vbo_manager);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - point_normal_geometry_registry_deinitialize failed.", resource_pipeline_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_resource_manager && NULL != tmp_resource_manager->vbo_manager) {
        gpu_buffer_manager_destroy(&tmp_resource_manager->vbo_manager);
    }
    if(rollback_point_created) {
        ret_subsystem_allocator = subsystem_allocator_rollback(allocator_, &rollback_point);
        if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("point_normal_geometry_resource_manager_create(%s) - subsystem_allocator rollback failed.", resource_pipeline_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_deinitialize(point_normal_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!point_normal_geometry_resource_manager_is_valid(resource_manager_)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_resource_manager_deinitialize(%s) - Precondition validation failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_registry = point_normal_geometry_registry_deinitialize(resource_manager_->registry, resource_manager_->vbo_manager);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("point_normal_geometry_resource_manager_deinitialize(%s) - point_normal_geometry_registry_deinitialize failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    resource_manager_->registry = NULL;

    gpu_buffer_manager_destroy(&resource_manager_->vbo_manager);

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_import(point_normal_geometry_resource_manager_t* resource_manager_, const char* resource_name_, const point_normal_vertex_t* vertices_, size_t vertex_count_, bool create_aabb_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;

    point_normal_geometry_t* geometry = NULL;
    bool exists = false;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = point_normal_geometry_registry_exists(resource_manager_->registry, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_import(%s) - point_normal_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret = RESOURCE_PIPELINE_BAD_OPERATION;
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_import(%s) - Provided resource_name_ is already registered.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    ret_geometry = point_normal_geometry_create_from_vertices(resource_manager_->vbo_manager, vertex_count_, vertices_, create_aabb_, &geometry);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = resource_pipeline_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_import(%s) - Failed to create point-notmal geometry. reason=geometry_create_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
        goto cleanup;
    }

    // Geometry Registryへ登録
    ret_resource_registry = point_normal_geometry_registry_register(resource_manager_->registry, resource_name_, &geometry, &tmp_geometry_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_import(%s) - Failed to create point-normal geometry. reason=geometry_register_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_);
        goto cleanup;
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != geometry) {
        ret_geometry = point_normal_geometry_destroy(resource_manager_->vbo_manager, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_import(%s) - point_normal_geometry_destroy failed.", resource_pipeline_result_to_str(ret));
        }
    }
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_acquire(point_normal_geometry_resource_manager_t* resource_manager_, const char* resource_name_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = point_normal_geometry_registry_acquire(resource_manager_->registry, resource_name_, &tmp_geometry_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_acquire(%s) - point_normal_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_release(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = point_normal_geometry_registry_release(resource_manager_->registry, resource_manager_->vbo_manager, geometry_id_);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_release(%s) - point_normal_geometry_registry_release failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_exists(point_normal_geometry_resource_manager_t* resource_manager_, const char* resource_name_, bool* out_exists_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = point_normal_geometry_registry_exists(resource_manager_->registry, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_exists(%s) - point_normal_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_exists_ = exists;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_exists_by_id(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, bool* out_exists_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = point_normal_geometry_registry_exists_by_id(resource_manager_->registry, geometry_id_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_exists_by_id(%s) - point_normal_geometry_registry_exists_by_id failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_exists_ = exists;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_draw_range_get(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, draw_range_t* out_draw_range_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    draw_range_t tmp_draw_range = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_draw_range_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = point_normal_geometry_registry_draw_range_get(resource_manager_->registry, geometry_id_, &tmp_draw_range);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_draw_range_get(%s) - point_normal_geometry_registry_draw_range_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_draw_range_ = tmp_draw_range;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_local_aabb_get(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, aabb_3d_t* out_aabb_3d_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    aabb_3d_t tmp_aabb_3d = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_aabb_3d_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = point_normal_geometry_registry_local_aabb_get(resource_manager_->registry, geometry_id_, &tmp_aabb_3d);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_local_aabb_get(%s) - point_normal_geometry_registry_local_aabb_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_aabb_3d_ = tmp_aabb_3d;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_resource_name_get(point_normal_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, const char** out_resource_name_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    const char* tmp_resource_name = NULL;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_resource_name_, ret, RESOURCE_PIPELINE_BAD_OPERATION);

    ret_resource_registry = point_normal_geometry_registry_resource_name_get(resource_manager_->registry, geometry_id_, &tmp_resource_name);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_resource_name_get(%s) - point_normal_geometry_registry_resource_name_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_resource_name_ = tmp_resource_name;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_vbo_bind(point_normal_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_bind(resource_manager_->vbo_manager, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_vbo_bind(%s) - gpu_buffer_manager_bind failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t point_normal_geometry_resource_manager_vbo_unbind(point_normal_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_unbind(resource_manager_->vbo_manager, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("point_normal_geometry_resource_manager_vbo_unbind(%s) - gpu_buffer_manager_unbind failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

void point_normal_geometry_resource_manager_vbo_status_get(const point_normal_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_) {
    if(NULL == resource_manager_ || NULL == out_status_) {
        return;
    }

    gpu_buffer_manager_status_get(resource_manager_->vbo_manager, out_status_);
}

bool point_normal_geometry_resource_manager_is_valid(const point_normal_geometry_resource_manager_t* resource_manager_) {
    if(NULL == resource_manager_) {
        return false;
    }
    if(!gpu_buffer_manager_is_valid(resource_manager_->vbo_manager)) {
        return false;
    }
    if(!point_normal_geometry_registry_is_valid(resource_manager_->registry)) {
        return false;
    }
    return true;
}
