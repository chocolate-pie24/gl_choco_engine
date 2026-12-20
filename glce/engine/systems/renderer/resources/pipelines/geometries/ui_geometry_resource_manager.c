// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/pipelines/geometries/ui_geometry_resource_manager.h"

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"
#include "engine/base/intmath.h"

#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/systems/renderer/resources/buffer_managers/core/buffer_manager_types.h"
#include "engine/systems/renderer/resources/buffer_managers/gpu_buffer_manager.h"
#include "engine/systems/renderer/resources/geometries/core/geometry_types.h"
#include "engine/systems/renderer/resources/geometries/ui_geometry.h"
#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"
#include "engine/systems/renderer/resources/registries/geometries/ui_geometry_registry.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_err_utils.h"

 struct ui_geometry_resource_manager {
    ui_geometry_registry_t* registry;
    gpu_buffer_manager_t* vbo_manager;
    gpu_buffer_manager_t* ebo_manager;
};

// resource_pipeline_result_t ui_geometry_resource_manager_import_from_file(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, ui_geometry_registry_t* geometry_registry_, const char* resource_name_, const char* resource_fullpath_, uint16_t* out_geometry_id_) {
//     resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

//     geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
//     loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;
//     resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
//     buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

//     ui_geom_config_t ui_geometry_config = { 0 };
//     ui_geometry_t* geometry = NULL;
//     ui_vertex_t ui_vertex[4] = { 0 };
//     const uint16_t ui_index[6] = {
//         0, 1, 2,
//         0, 2, 3
//     };
//     gpu_buffer_range_t tmp_vertex_buffer_range = { 0 };
//     gpu_buffer_range_t tmp_index_buffer_range = { 0 };
//     bool vbo_written = false;
//     bool ebo_written = false;
//     size_t vbo_write_size = 0;
//     size_t ebo_write_size = 0;
//     bool exists = false;

//     const size_t vertex_count = 4;
//     const size_t index_count = 6;
//     uint16_t tmp_geometry_id = 0;

//     IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(resource_fullpath_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

//     ret_resource_registry = ui_geometry_registry_exists(geometry_registry_, resource_name_, &exists);
//     if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
//         ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
//         ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - ui_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
//         goto cleanup;
//     }
//     if(exists) {
//         ret_resource_registry = ui_geometry_registry_acquire(geometry_registry_, resource_name_, &tmp_geometry_id);
//         if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
//             ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - ui_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
//             goto cleanup;
//         }
//     } else {
//         ret_loader = ui_geom_config_loader_load(resource_fullpath_, &ui_geometry_config);
//         if(LOADER_SUCCESS != ret_loader) {
//             ret = resource_pipeline_result_convert_loader(ret_loader);
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - Failed to import ui geometry. reason=ui_geom_config_load_failed, geometry_name='%s'", resource_pipeline_result_to_str(ret), resource_name_);
//             goto cleanup;
//         }

//         ui_vertex[0].position = vec2f_zero();
//         ui_vertex[1].position = vec2f_initialize((float)ui_geometry_config.icon_width, 0.0f);
//         ui_vertex[2].position = vec2f_initialize((float)ui_geometry_config.icon_width, (float)ui_geometry_config.icon_height);
//         ui_vertex[3].position = vec2f_initialize(0.0f, (float)ui_geometry_config.icon_height);

//         ui_vertex[0].tex_coord = vec2f_initialize(0.0f, 1.0f);
//         ui_vertex[1].tex_coord = vec2f_initialize(1.0f, 1.0f);
//         ui_vertex[2].tex_coord = vec2f_initialize(1.0f, 0.0f);
//         ui_vertex[3].tex_coord = vec2f_zero();

//         ret_geometry = ui_geometry_create_from_indexed_data(vertex_count, ui_vertex, index_count, ui_index, &geometry);
//         if(GEOMETRY_SUCCESS != ret_geometry) {
//             ret = resource_pipeline_result_convert_geometry(ret_geometry);
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - Failed to import ui geometry. reason=geometry_create_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count);
//             goto cleanup;
//         }

//         if(!size_mul_checked(vertex_count, sizeof(ui_vertex_t), &vbo_write_size)) {
//             ret = RESOURCE_PIPELINE_OVERFLOW;
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - vbo write size overflow failed.", resource_pipeline_result_to_str(ret));
//             goto cleanup;
//         }
//         ret_buffer_manager = gpu_buffer_manager_write(vbo_manager_, vbo_write_size, ui_vertex, &tmp_vertex_buffer_range.allocation_info);
//         if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
//             ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - Failed to import ui geometry. reason=vbo_write_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count);
//             goto cleanup;
//         }
//         vbo_written = true;
//         // Renderer FrontendによってGPU Buffer Managerのbase_alignはsizeof(ui_vertex_t)に設定されている。
//         // gpu_buffer_manager_write()の成功契約によりallocation offsetはsizeof(ui_vertex_t)の整数倍であることが保証されるため、
//         // ここではalignmentの再検査を行わない。
//         tmp_vertex_buffer_range.draw_range.first = tmp_vertex_buffer_range.allocation_info.offset / sizeof(ui_vertex_t);
//         tmp_vertex_buffer_range.draw_range.count = vertex_count;

//         if(!size_mul_checked(index_count, sizeof(uint16_t), &ebo_write_size)) {
//             ret = RESOURCE_PIPELINE_OVERFLOW;
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - ebo write size overflow failed.", resource_pipeline_result_to_str(ret));
//             goto cleanup;
//         }
//         ret_buffer_manager = gpu_buffer_manager_write(ebo_manager_, ebo_write_size, ui_index, &tmp_index_buffer_range.allocation_info);
//         if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
//             ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - Failed to import ui geometry. reason=ebo_write_failed, geometry_name='%s', index_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, index_count);
//             goto cleanup;
//         }
//         ebo_written = true;
//         tmp_index_buffer_range.draw_range.first = tmp_index_buffer_range.allocation_info.offset / sizeof(uint16_t);
//         tmp_index_buffer_range.draw_range.count = index_count;

//         ret_resource_registry = ui_geometry_registry_register(geometry_registry_, resource_name_, &geometry, &tmp_vertex_buffer_range, &tmp_index_buffer_range, &tmp_geometry_id);
//         if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
//             ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - Failed to import ui geometry. reason=geometry_register_failed, geometry_name='%s', vertex_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count);
//             goto cleanup;
//         }
//     }

//     *out_geometry_id_ = tmp_geometry_id;

//     ret = RESOURCE_PIPELINE_SUCCESS;

// cleanup:
//     if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret) {
//         return ret;
//     }
//     if(RESOURCE_PIPELINE_SUCCESS != ret && vbo_written) {
//         ret_buffer_manager = gpu_buffer_manager_free(vbo_manager_, &tmp_vertex_buffer_range.allocation_info);
//         if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
//             ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - VBO rollback failed.", resource_pipeline_result_to_str(ret));
//             return ret;
//         }
//     }
//     if(RESOURCE_PIPELINE_SUCCESS != ret && ebo_written) {
//         ret_buffer_manager = gpu_buffer_manager_free(ebo_manager_, &tmp_index_buffer_range.allocation_info);
//         if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
//             ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
//             ERROR_MESSAGE("ui_geometry_resource_manager_import_from_file(%s) - EBO rollback failed.", resource_pipeline_result_to_str(ret));
//             return ret;
//         }
//     }
//     ui_geometry_destroy(&geometry);
//     return ret;
// }

// resource_pipeline_result_t ui_geometry_resource_manager_release(gpu_buffer_manager_t* vbo_manager_, gpu_buffer_manager_t* ebo_manager_, ui_geometry_registry_t* geometry_registry_, uint16_t geometry_id_) {
//     resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

//     resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

//     IF_ARG_NULL_GOTO_CLEANUP(vbo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(ebo_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
//     IF_ARG_NULL_GOTO_CLEANUP(geometry_registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

//     ret_resource_registry = ui_geometry_registry_release(geometry_registry_, vbo_manager_, ebo_manager_, geometry_id_);
//     if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
//         ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
//         ERROR_MESSAGE("ui_geometry_resource_manager_release(%s) - ui_geometry_resource_manager_release failed.", resource_pipeline_result_to_str(ret));
//         goto cleanup;
//     }

//     ret = RESOURCE_PIPELINE_SUCCESS;

// cleanup:
//     return ret;
// }

resource_pipeline_result_t ui_geometry_resource_manager_create(const ui_geometry_resource_manager_config_t* config_, renderer_backend_context_t* backend_context_, subsystem_allocator_t* allocator_, ui_geometry_resource_manager_t** out_resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    ui_geometry_resource_manager_t* tmp_resource_manager = NULL;

    gpu_buffer_manager_config_t vbo_manager_config = { 0 };
    gpu_buffer_manager_config_t ebo_manager_config = { 0 };
    subsystem_allocator_rollback_point_t rollback_point = { 0 };
    size_t vertex_buffer_size = 0;
    size_t index_buffer_size = 0;
    bool rollback_point_created = false;

    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(allocator_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_resource_manager_, ret, RESOURCE_PIPELINE_BAD_OPERATION);
    if(0 == config_->ui_capacity || 0 == config_->max_allocation_count || 0 == config_->max_geometry_count) {
        ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - Provided config_ is not valid.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret_subsystem_allocator = subsystem_allocator_rollback_point_get(allocator_, &rollback_point);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_pipeline_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - subsystem_allocator_rollback_point_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    rollback_point_created = true;

    ret_subsystem_allocator = subsystem_allocator_allocate(allocator_, sizeof(ui_geometry_resource_manager_t), SUBSYSTEM_ALLOCATOR_MEMORY_TAG_RENDERER, (void**)&tmp_resource_manager);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = resource_pipeline_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - subsystem_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    // Vertex buffer.
    if(!size_mul_checked(config_->ui_capacity, sizeof(ui_vertex_t) * 4, &vertex_buffer_size)) {
        ret = RESOURCE_PIPELINE_OVERFLOW;
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - Vertex buffer size overflow.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    vbo_manager_config.base_align = sizeof(ui_vertex_t);
    vbo_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    vbo_manager_config.gpu_buffer_size = vertex_buffer_size;
    vbo_manager_config.max_allocation_count = config_->max_allocation_count;
    ret_buffer_manager = gpu_buffer_manager_create(backend_context_, &vbo_manager_config, &tmp_resource_manager->vbo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - gpu_buffer_manager_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    // Index buffer.
    if(!size_mul_checked(config_->ui_capacity, sizeof(uint16_t) * 6, &index_buffer_size)) {
        ret = RESOURCE_PIPELINE_OVERFLOW;
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - Index buffer size overflow.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    ebo_manager_config.base_align = sizeof(uint16_t);
    ebo_manager_config.buffer_usage = BUFFER_USAGE_STATIC;
    ebo_manager_config.gpu_buffer_size = index_buffer_size;
    ebo_manager_config.max_allocation_count = config_->max_allocation_count;
    ret_buffer_manager = gpu_buffer_manager_create(backend_context_, &ebo_manager_config, &tmp_resource_manager->ebo_manager);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - gpu_buffer_manager_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    // Geometry Registry.
    ret_resource_registry = ui_geometry_registry_create(config_->max_geometry_count, allocator_, &tmp_resource_manager->registry);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - ui_geometry_registry_create failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_geometry_resource_manager_is_valid(tmp_resource_manager)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - Result validation failed.", resource_pipeline_result_to_str(ret));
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
        ret_resource_registry = ui_geometry_registry_deinitialize(tmp_resource_manager->registry, tmp_resource_manager->vbo_manager, tmp_resource_manager->ebo_manager);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - ui_geometry_registry_deinitialize failed.", resource_pipeline_result_to_str(ret));
            return ret;
        }
    }
    if(NULL != tmp_resource_manager && NULL != tmp_resource_manager->ebo_manager) {
        gpu_buffer_manager_destroy(&tmp_resource_manager->ebo_manager);
    }
    if(NULL != tmp_resource_manager && NULL != tmp_resource_manager->vbo_manager) {
        gpu_buffer_manager_destroy(&tmp_resource_manager->vbo_manager);
    }
    if(rollback_point_created) {
        ret_subsystem_allocator = subsystem_allocator_rollback(allocator_, &rollback_point);
        if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("ui_geometry_resource_manager_create(%s) - subsystem_allocator rollback failed.", resource_pipeline_result_to_str(ret));
            return ret;
        }
    }
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_deinitialize(ui_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_geometry_resource_manager_is_valid(resource_manager_)) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_geometry_resource_manager_deinitialize(%s) - Precondition validation failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_registry = ui_geometry_registry_deinitialize(resource_manager_->registry, resource_manager_->vbo_manager, resource_manager_->ebo_manager);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_geometry_resource_manager_deinitialize(%s) - ui_geometry_registry_deinitialize failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    resource_manager_->registry = NULL;

    gpu_buffer_manager_destroy(&resource_manager_->vbo_manager);
    gpu_buffer_manager_destroy(&resource_manager_->ebo_manager);

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_resource_import(ui_geometry_resource_manager_t* resource_manager_, const char* resource_name_, const ui_vertex_t* vertices_, size_t vertex_count_, const uint16_t* indices_, size_t index_count_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    geometry_result_t ret_geometry = GEOMETRY_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;

    ui_geometry_t* geometry = NULL;
    bool exists = false;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(vertices_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(indices_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = ui_geometry_registry_exists(resource_manager_->registry, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("ui_geometry_resource_manager_resource_import(%s) - ui_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret = RESOURCE_PIPELINE_BAD_OPERATION;
        ERROR_MESSAGE("ui_geometry_resource_manager_resource_import(%s) - Provided resource_name_ is already registered.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    ret_geometry = ui_geometry_create_from_indexed_data(resource_manager_->vbo_manager, resource_manager_->ebo_manager, vertex_count_, vertices_, index_count_, indices_, &geometry);
    if(GEOMETRY_SUCCESS != ret_geometry) {
        ret = resource_pipeline_result_convert_geometry(ret_geometry);
        ERROR_MESSAGE("ui_geometry_resource_manager_resource_import(%s) - Failed to create ui geometry. reason=geometry_create_failed, geometry_name='%s', vertex_count=%zu, index_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_, index_count_);
        goto cleanup;
    }

    // Geometry Registryへ登録
    ret_resource_registry = ui_geometry_registry_register(resource_manager_->registry, resource_name_, &geometry, &tmp_geometry_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("ui_geometry_resource_manager_resource_import(%s) - Failed to create ui geometry. reason=geometry_register_failed, geometry_name='%s', vertex_count=%zu, index_count=%zu", resource_pipeline_result_to_str(ret), resource_name_, vertex_count_, index_count_);
        goto cleanup;
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret || RESOURCE_PIPELINE_SUCCESS == ret) {
        return ret;
    }
    if(NULL != geometry) {
        ret_geometry = ui_geometry_destroy(resource_manager_->vbo_manager, resource_manager_->ebo_manager, &geometry);
        if(GEOMETRY_SUCCESS != ret_geometry) {
            ret = RESOURCE_PIPELINE_DATA_CORRUPTED;
            ERROR_MESSAGE("ui_geometry_resource_manager_resource_import(%s) - ui_geometry_destroy failed.", resource_pipeline_result_to_str(ret));
        }
    }
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_resource_acquire(ui_geometry_resource_manager_t* resource_manager_, const char* resource_name_, uint16_t* out_geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    uint16_t tmp_geometry_id = 0;

    // Preconditions
    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = ui_geometry_registry_acquire(resource_manager_->registry, resource_name_, &tmp_geometry_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("ui_geometry_resource_manager_resource_acquire(%s) - ui_geometry_registry_acquire failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_geometry_id_ = tmp_geometry_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_resource_release(ui_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = ui_geometry_registry_release(resource_manager_->registry, resource_manager_->vbo_manager, resource_manager_->ebo_manager, geometry_id_);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("ui_geometry_resource_manager_resource_release(%s) - ui_geometry_registry_release failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_resource_exists(ui_geometry_resource_manager_t* resource_manager_, const char* resource_name_, bool* out_exists_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_exists_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = ui_geometry_registry_exists(resource_manager_->registry, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("ui_geometry_resource_manager_resource_exists(%s) - ui_geometry_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_exists_ = exists;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_draw_range_get(ui_geometry_resource_manager_t* resource_manager_, uint16_t geometry_id_, draw_range_t* out_vertex_range_, draw_range_t* out_index_range_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    draw_range_t tmp_vertex_range = { 0 };
    draw_range_t tmp_index_range = { 0 };

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_vertex_range_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_index_range_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = ui_geometry_registry_draw_range_get(resource_manager_->registry, geometry_id_, &tmp_vertex_range, &tmp_index_range);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("ui_geometry_resource_manager_draw_range_get(%s) - ui_geometry_registry_draw_range_get failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    *out_vertex_range_ = tmp_vertex_range;
    *out_index_range_ = tmp_index_range;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_vbo_bind(ui_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_bind(resource_manager_->vbo_manager, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_resource_manager_vbo_bind(%s) - gpu_buffer_manager_bind failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_ebo_bind(ui_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_bind(resource_manager_->ebo_manager, GPU_BUFFER_TARGET_INDEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_resource_manager_ebo_bind(%s) - gpu_buffer_manager_bind failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_vbo_unbind(ui_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_unbind(resource_manager_->vbo_manager, GPU_BUFFER_TARGET_VERTEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_resource_manager_vbo_unbind(%s) - gpu_buffer_manager_unbind failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

resource_pipeline_result_t ui_geometry_resource_manager_ebo_unbind(ui_geometry_resource_manager_t* resource_manager_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    buffer_manager_result_t ret_buffer_manager = BUFFER_MANAGER_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_buffer_manager = gpu_buffer_manager_unbind(resource_manager_->ebo_manager, GPU_BUFFER_TARGET_INDEX);
    if(BUFFER_MANAGER_SUCCESS != ret_buffer_manager) {
        ret = resource_pipeline_result_convert_buffer_manager(ret_buffer_manager);
        ERROR_MESSAGE("ui_geometry_resource_manager_ebo_unbind(%s) - gpu_buffer_manager_unbind failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

void ui_geometry_resource_manager_vbo_status_get(const ui_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_) {
    if(NULL == resource_manager_ || NULL == out_status_) {
        return;
    }

    gpu_buffer_manager_status_get(resource_manager_->vbo_manager, out_status_);
}

void ui_geometry_resource_manager_ebo_status_get(const ui_geometry_resource_manager_t* resource_manager_, gpu_buffer_manager_status_t* out_status_) {
    if(NULL == resource_manager_ || NULL == out_status_) {
        return;
    }

    gpu_buffer_manager_status_get(resource_manager_->ebo_manager, out_status_);
}

bool ui_geometry_resource_manager_is_valid(const ui_geometry_resource_manager_t* resource_manager_) {
    if(NULL == resource_manager_) {
        return false;
    }
    if(!gpu_buffer_manager_is_valid(resource_manager_->vbo_manager)) {
        return false;
    }
    if(!gpu_buffer_manager_is_valid(resource_manager_->ebo_manager)) {
        return false;
    }
    if(!ui_geometry_registry_is_valid(resource_manager_->registry)) {
        return false;
    }
    return true;
}
