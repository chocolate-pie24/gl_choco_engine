// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/renderer_frontend/mesh_resource_operations/ui_mesh_resource_operation.h"

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/core/geometry_primitive/vertex.h"

#include "engine/containers/choco_string.h"

#include "engine/systems/renderer/core/renderer_types.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_texture_types.h"

#include "engine/systems/renderer/resources/textures/texture_resource.h"
#include "engine/systems/renderer/resources/meshes/ui_mesh.h"

#include "engine/systems/renderer/resources/registries/core/resource_registry_types.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/ui_geom_config_loader.h"
#include "engine/systems/renderer/resources/loaders/bmp_loader.h"

#include "engine/systems/renderer/resources/registries/texture/texture_registry.h"

#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/texture_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/internal/ui_geometry_import_config_internal.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/texture_import_config.h"
#include "engine/systems/renderer/resources/pipelines/import_configs/ui_geometry_import_config.h"
#include "engine/systems/renderer/resources/pipelines/geometries/ui_geometry_resource_manager.h"

#include "engine/systems/renderer/renderer_frontend/internal/renderer_frontend_internal.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_err_utils.h"

static renderer_frontend_result_t ui_geometry_import_or_acquire(ui_geometry_resource_manager_t* resource_manager_, const ui_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_);
static renderer_frontend_result_t texture_import_or_acquire(const renderer_backend_context_t* backend_context_, texture_registry_t* registry_, const texture_import_config_t* import_config_, uint16_t* out_texture_id_);
static renderer_frontend_result_t solid_color_texture_generate(uint8_t red_, uint8_t green_, uint8_t blue_, texture_pixel_layout_t* out_layout_, uint8_t** out_pixels_);

renderer_frontend_result_t renderer_frontend_ui_mesh_import_or_acquire(renderer_frontend_t* renderer_frontend_, const ui_geometry_import_config_t* geometry_config_, const texture_import_config_t* texture_config_, ui_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    ui_mesh_t tmp_mesh = { 0 };
    bool geometry_acquired = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(texture_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret = ui_geometry_import_or_acquire(renderer_frontend_->ui_geometry_resource_manager, geometry_config_, &tmp_mesh.geometry_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_or_acquire(%s) - ui_geometry_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_acquired = true;

    ret = texture_import_or_acquire(renderer_frontend_->renderer_backend_context, renderer_frontend_->texture_registry, texture_config_, &tmp_mesh.texture_id);
    if(RENDERER_FRONTEND_SUCCESS != ret) {
        ERROR_MESSAGE("renderer_frontend_ui_mesh_import_or_acquire(%s) - texture_import_or_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(geometry_acquired) {
        ret_resource_pipeline = ui_geometry_resource_manager_resource_release(renderer_frontend_->ui_geometry_resource_manager, tmp_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_ui_mesh_import_or_acquire(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
        }
    }

    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_mesh_acquire(renderer_frontend_t* renderer_frontend_, const char* geometry_resource_name_, const char* texture_resource_name_, ui_mesh_t* out_mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    ui_mesh_t tmp_mesh = { 0 };
    bool geometry_acquired = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(geometry_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(texture_resource_name_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    ret_resource_pipeline = ui_geometry_resource_manager_resource_acquire(renderer_frontend_->ui_geometry_resource_manager, geometry_resource_name_, &tmp_mesh.geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_acquire(%s) - ui_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    geometry_acquired = true;

    ret_resource_registry = texture_registry_acquire(renderer_frontend_->texture_registry, texture_resource_name_, &tmp_mesh.texture_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_acquire(%s) - texture_registry_acquire failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    *out_mesh_ = tmp_mesh;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(geometry_acquired) {
        ret_resource_pipeline = ui_geometry_resource_manager_resource_release(renderer_frontend_->ui_geometry_resource_manager, tmp_mesh.geometry_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("renderer_frontend_ui_mesh_acquire(%s) - Geometry rollback failed.", renderer_frontend_result_to_str(ret));
        }
    }
    return ret;
}

renderer_frontend_result_t renderer_frontend_ui_mesh_release(renderer_frontend_t* renderer_frontend_, const ui_mesh_t* mesh_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    bool geometry_exists = false;
    bool texture_exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(mesh_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);

    // Preflight.
    ret_resource_pipeline = ui_geometry_resource_manager_resource_exists_by_id(renderer_frontend_->ui_geometry_resource_manager, mesh_->geometry_id, &geometry_exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_release(%s) - ui_geometry_resource_manager_resource_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    ret_resource_registry = texture_registry_exists_by_id(renderer_frontend_->texture_registry, mesh_->texture_id, &texture_exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("renderer_frontend_ui_mesh_release(%s) - texture_registry_exists_by_id failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(!geometry_exists || !texture_exists) {
        ret = RENDERER_FRONTEND_BAD_OPERATION;
        ERROR_MESSAGE("renderer_frontend_ui_mesh_release(%s) - Provided mesh_ is not registered.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_pipeline = ui_geometry_resource_manager_resource_release(renderer_frontend_->ui_geometry_resource_manager, mesh_->geometry_id);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED; // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_ui_mesh_release(%s) - ui_geometry_resource_manager_resource_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret_resource_registry = texture_registry_release(renderer_frontend_->texture_registry, mesh_->texture_id);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;  // Preflightで登録済みを確認しているので、releaseでの失敗はcorrupted.
        ERROR_MESSAGE("renderer_frontend_ui_mesh_release(%s) - texture_registry_release failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

static renderer_frontend_result_t ui_geometry_import_or_acquire(ui_geometry_resource_manager_t* resource_manager_, const ui_geometry_import_config_t* import_config_, uint16_t* out_geometry_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_pipeline_result_t ret_resource_pipeline = RESOURCE_PIPELINE_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;

    uint16_t tmp_id = 0;

    ui_vertex_t ui_vertex[4] = { 0 };
    const uint16_t ui_index[6] = {
        0, 1, 2,
        0, 2, 3
    };
    ui_geom_config_t ui_geometry_config = { 0 };

    bool exists = false;

    IF_ARG_NULL_GOTO_CLEANUP(resource_manager_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_geometry_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!ui_geometry_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("ui_geometry_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif

    ret_resource_pipeline = ui_geometry_resource_manager_resource_exists(resource_manager_, choco_string_c_str(import_config_->resource_name), &exists);
    if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
        ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
        ERROR_MESSAGE("ui_geometry_import_or_acquire(%s) - ui_geometry_resource_manager_resource_exists failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_pipeline = ui_geometry_resource_manager_resource_acquire(resource_manager_, choco_string_c_str(import_config_->resource_name), &tmp_id);
        if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
            ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
            ERROR_MESSAGE("ui_geometry_import_or_acquire(%s) - ui_geometry_resource_manager_resource_acquire failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_VERTICES == import_config_->source_type) {
            ret_resource_pipeline = ui_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), import_config_->source.indexed_data.vertices, import_config_->source.indexed_data.vertex_count, import_config_->source.indexed_data.indices, import_config_->source.indexed_data.index_count, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("ui_geometry_import_or_acquire(%s) - ui_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        } else if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            ret_loader = ui_geom_config_loader_load(choco_string_c_str(import_config_->source.file.file_fullpath), &ui_geometry_config);
            if(LOADER_SUCCESS != ret_loader) {
                ret = renderer_frontend_result_convert_loader(ret_loader);
                ERROR_MESSAGE("ui_geometry_import_or_acquire(%s) - ui_geom_config_loader_load failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            ui_vertex[0].position = vec2f_zero();
            ui_vertex[1].position = vec2f_initialize((float)ui_geometry_config.icon_width, 0.0f);
            ui_vertex[2].position = vec2f_initialize((float)ui_geometry_config.icon_width, (float)ui_geometry_config.icon_height);
            ui_vertex[3].position = vec2f_initialize(0.0f, (float)ui_geometry_config.icon_height);

            ui_vertex[0].tex_coord = vec2f_initialize(0.0f, 1.0f);
            ui_vertex[1].tex_coord = vec2f_initialize(1.0f, 1.0f);
            ui_vertex[2].tex_coord = vec2f_initialize(1.0f, 0.0f);
            ui_vertex[3].tex_coord = vec2f_zero();

            ret_resource_pipeline = ui_geometry_resource_manager_resource_import(resource_manager_, choco_string_c_str(import_config_->resource_name), ui_vertex, 4, ui_index, 6, &tmp_id);
            if(RESOURCE_PIPELINE_SUCCESS != ret_resource_pipeline) {
                ret = renderer_frontend_result_convert_resource_pipeline(ret_resource_pipeline);
                ERROR_MESSAGE("ui_geometry_import_or_acquire(%s) - ui_geometry_resource_manager_resource_import failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("ui_geometry_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_geometry_id_ = tmp_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    return ret;
}

static renderer_frontend_result_t texture_import_or_acquire(const renderer_backend_context_t* backend_context_, texture_registry_t* registry_, const texture_import_config_t* import_config_, uint16_t* out_texture_id_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;
    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;

    texture_resource_t* tmp_texture_resource = NULL;
    texture_gpu_config_t gpu_config;
    texture_pixel_layout_t pixel_layout = { 0 };
    uint8_t* tmp_pixels = NULL;

    bool exists = false;
    uint16_t tmp_texture_id = 0;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(import_config_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_id_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
#if defined(DEBUG_BUILD) || defined(TEST_BUILD)
    if(!texture_import_config_is_valid(import_config_)) {
        ret = RENDERER_FRONTEND_DATA_CORRUPTED;
        ERROR_MESSAGE("texture_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }
#endif
    if(RESOURCE_IMPORT_SOURCE_BUILTIN == import_config_->source_type) {
        if(MAX_BUILTIN_TEXTURE_COUNT <= import_config_->source.builtin.builtin_texture_id) {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("texture_import_or_acquire(%s) - Provided import_config_ is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_resource_registry = texture_registry_exists_by_id(registry_, import_config_->source.builtin.builtin_texture_id, &exists);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry || !exists) {
            ret = RENDERER_FRONTEND_DATA_CORRUPTED;
            ERROR_MESSAGE("texture_import_or_acquire(%s) - Builtin texture not found. Registry is corrupted.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_resource_registry = texture_registry_exists(registry_, choco_string_c_str(import_config_->resource_name), &exists);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_registry_exists failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    if(exists) {
        if(RESOURCE_IMPORT_SOURCE_BUILTIN == import_config_->source_type) {
            tmp_texture_id = import_config_->source.builtin.builtin_texture_id;
        } else {
            ret_resource_registry = texture_registry_acquire(registry_, choco_string_c_str(import_config_->resource_name), &tmp_texture_id);
            if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
                ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
                ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_registry_acquire failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
        }
    } else {
        if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            ret_loader = bmp_loader_load(choco_string_c_str(import_config_->source.file.file_fullpath), &pixel_layout, &tmp_pixels);
            if(LOADER_SUCCESS != ret_loader) {
                ret = renderer_frontend_result_convert_loader(ret_loader);
                ERROR_MESSAGE("texture_import_or_acquire(%s) - bmp_loader_load.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            // Texture Resource生成
            if(3 == pixel_layout.channel_count) {
                gpu_config.format = TEXTURE_FORMAT_RGB8;
            } else if(4 == pixel_layout.channel_count) {
                gpu_config.format = TEXTURE_FORMAT_RGBA8;
            } else {
                ret = RENDERER_FRONTEND_RUNTIME_ERROR;
                ERROR_MESSAGE("texture_import_or_acquire(%s) - Invalid texture channel count.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            gpu_config.mag_filter_config = TEXTURE_MAG_FILTER_CONFIG_NEAREST;
            gpu_config.min_filter_config = TEXTURE_MIN_FILTER_CONFIG_NEAREST;
            gpu_config.wrap_config_s_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
            gpu_config.wrap_config_t_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
            ret_texture = texture_resource_create(backend_context_, &gpu_config, pixel_layout.width, pixel_layout.height, tmp_pixels, &tmp_texture_resource);
            if(TEXTURE_SUCCESS != ret_texture) {
                ret = renderer_frontend_result_convert_texture(ret_texture);
                ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_resource_create failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            bmp_loader_pixels_destroy(&tmp_pixels);
        } else if(RESOURCE_IMPORT_SOURCE_TEXTURE_SOLID_COLOR == import_config_->source_type) {
            ret = solid_color_texture_generate(import_config_->source.solid_color.red, import_config_->source.solid_color.green, import_config_->source.solid_color.blue, &pixel_layout, &tmp_pixels);
            if(RENDERER_FRONTEND_SUCCESS != ret) {
                ERROR_MESSAGE("texture_import_or_acquire(%s) - solid_color_texture_generate failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }

            // GPU側リソース生成
            if(3 == pixel_layout.channel_count) {
                gpu_config.format = TEXTURE_FORMAT_RGB8;
            } else if(4 == pixel_layout.channel_count) {
                gpu_config.format = TEXTURE_FORMAT_RGBA8;
            } else {
                ret = RENDERER_FRONTEND_RUNTIME_ERROR;
                ERROR_MESSAGE("texture_import_or_acquire(%s) - Invalid texture channel count.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            gpu_config.mag_filter_config = TEXTURE_MAG_FILTER_CONFIG_NEAREST;
            gpu_config.min_filter_config = TEXTURE_MIN_FILTER_CONFIG_NEAREST;
            gpu_config.wrap_config_s_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
            gpu_config.wrap_config_t_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
            ret_texture = texture_resource_create(backend_context_, &gpu_config, pixel_layout.width, pixel_layout.height, tmp_pixels, &tmp_texture_resource);
            if(TEXTURE_SUCCESS != ret_texture) {
                ret = renderer_frontend_result_convert_texture(ret_texture);
                ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_resource_create failed.", renderer_frontend_result_to_str(ret));
                goto cleanup;
            }
            general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        } else {
            ret = RENDERER_FRONTEND_INVALID_ARGUMENT;
            ERROR_MESSAGE("texture_import_or_acquire(%s) - Provided import source type is not valid.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
        ret_resource_registry = texture_registry_register(registry_, choco_string_c_str(import_config_->resource_name), &tmp_texture_resource, &tmp_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = renderer_frontend_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_import_or_acquire(%s) - texture_registry_register failed.", renderer_frontend_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_texture_id_ = tmp_texture_id;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(RENDERER_FRONTEND_DATA_CORRUPTED == ret || RENDERER_FRONTEND_SUCCESS == ret) {
        return ret;
    }
    if(NULL != tmp_pixels) {
        if(RESOURCE_IMPORT_SOURCE_FILE == import_config_->source_type) {
            bmp_loader_pixels_destroy(&tmp_pixels);
        } else {
            general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
    }
    texture_resource_destroy(&tmp_texture_resource);
    return ret;
}

static renderer_frontend_result_t solid_color_texture_generate(uint8_t red_, uint8_t green_, uint8_t blue_, texture_pixel_layout_t* out_layout_, uint8_t** out_pixels_) {
    renderer_frontend_result_t ret = RENDERER_FRONTEND_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    const int32_t tmp_width = 32;
    const int32_t tmp_height = 32;
    const size_t pixel_size = (size_t)tmp_width * (size_t)tmp_height * (size_t)3;
    uint8_t* tmp_pixels = NULL;
    size_t pixel_count = 0;

    IF_ARG_NULL_GOTO_CLEANUP(out_layout_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_pixels_, ret, RENDERER_FRONTEND_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_pixels_, ret, RENDERER_FRONTEND_BAD_OPERATION);

    ret_general_allocator = general_allocator_allocate(pixel_size, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_pixels);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = renderer_frontend_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("solid_color_texture_generate(%s) - general_allocator_allocate failed.", renderer_frontend_result_to_str(ret));
        goto cleanup;
    }

    pixel_count = (size_t)tmp_width * (size_t)tmp_height;
    for(size_t i = 0, ii = 0; i != pixel_count; ++i, ii += 3) {
        tmp_pixels[ii] = red_;
        tmp_pixels[ii + 1] = green_;
        tmp_pixels[ii + 2] = blue_;
    }

    out_layout_->channel_count = 3;
    out_layout_->width = tmp_width;
    out_layout_->height = tmp_height;
    *out_pixels_ = tmp_pixels;

    tmp_pixels = NULL;

    ret = RENDERER_FRONTEND_SUCCESS;

cleanup:
    if(NULL != tmp_pixels) {
        general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        tmp_pixels = NULL;
    }
    return ret;
}
