// SPDX-License-Identifier: MIT
// Copyright (c) 2026 chocolate-pie24

#include "engine/systems/renderer/resources/pipelines/texture/texture_pipeline.h"

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"

#include "engine/systems/renderer/renderer_backend/core/renderer_backend_texture_types.h"

#include "engine/systems/renderer/resources/loaders/core/loader_types.h"
#include "engine/systems/renderer/resources/loaders/bmp_loader.h"
#include "engine/systems/renderer/resources/textures/texture_resource.h"
#include "engine/systems/renderer/resources/registries/texture/texture_registry.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_types.h"
#include "engine/systems/renderer/resources/pipelines/core/resource_pipeline_err_utils.h"

static resource_pipeline_result_t solid_color_texture_generate(uint8_t red_, uint8_t green_, uint8_t blue_, texture_pixel_layout_t* out_layout_, uint8_t** out_pixels_);

resource_pipeline_result_t texture_pipeline_import_from_bmp(const renderer_backend_context_t* backend_context_, texture_registry_t* registry_, const char* resource_name_, const char* texture_fullpath_, uint16_t* out_texture_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;
    loader_result_t ret_loader = LOADER_INVALID_ARGUMENT;

    texture_resource_t* tmp_texture_resource = NULL;
    texture_pixel_layout_t pixel_layout = { 0 };
    uint8_t* tmp_pixels = NULL;

    texture_gpu_config_t gpu_config;

    uint16_t tmp_texture_id = 0;
    bool exists = false;

    // 入力値検証
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(texture_fullpath_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = texture_registry_exists(registry_, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("texture_pipeline_import_from_bmp(%s) - texture_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = texture_registry_acquire(registry_, resource_name_, &tmp_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_pipeline_import_from_bmp(%s) - texture_registry_acquire failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret_loader = bmp_loader_load(texture_fullpath_, &pixel_layout, &tmp_pixels);
        if(LOADER_SUCCESS != ret_loader) {
            ret = resource_pipeline_result_convert_loader(ret_loader);
            ERROR_MESSAGE("texture_pipeline_import_from_bmp(%s) - Failed to load BMP file(%s).", resource_pipeline_result_to_str(ret), texture_fullpath_);
            goto cleanup;
        }

        // Texture Resource生成
        if(3 == pixel_layout.channel_count) {
            gpu_config.format = TEXTURE_FORMAT_RGB8;
        } else if(4 == pixel_layout.channel_count) {
            gpu_config.format = TEXTURE_FORMAT_RGBA8;
        } else {
            ret = RESOURCE_PIPELINE_RUNTIME_ERROR;
            ERROR_MESSAGE("texture_pipeline_import_from_bmp(%s) - Invalid texture channel count.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
        gpu_config.mag_filter_config = TEXTURE_MAG_FILTER_CONFIG_NEAREST;
        gpu_config.min_filter_config = TEXTURE_MIN_FILTER_CONFIG_NEAREST;
        gpu_config.wrap_config_s_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
        gpu_config.wrap_config_t_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
        ret_texture = texture_resource_create(backend_context_, &gpu_config, pixel_layout.width, pixel_layout.height, tmp_pixels, &tmp_texture_resource);
        if(TEXTURE_SUCCESS != ret_texture) {
            ret = resource_pipeline_result_convert_texture(ret_texture);
            ERROR_MESSAGE("texture_pipeline_import_from_bmp(%s) - texture_resource_create failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
        bmp_loader_pixels_destroy(&tmp_pixels);

        // Registry登録(tmp_texture_resourceはregistry側にmoveされる)
        ret_resource_registry = texture_registry_register(registry_, resource_name_, &tmp_texture_resource, &tmp_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_pipeline_import_from_bmp(%s) - texture_registry_register failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_texture_id_ = tmp_texture_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret) {
        return ret;
    }
    if(RESOURCE_PIPELINE_SUCCESS != ret) {
        if(NULL != tmp_pixels) {
            bmp_loader_pixels_destroy(&tmp_pixels);
        }
        texture_resource_destroy(&tmp_texture_resource);
    }
    return ret;
}

resource_pipeline_result_t texture_pipeline_import_from_solid_color(const renderer_backend_context_t* backend_context_, texture_registry_t* registry_, const char* resource_name_, uint8_t red_, uint8_t green_, uint8_t blue_, uint16_t* out_texture_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    texture_result_t ret_texture = TEXTURE_INVALID_ARGUMENT;
    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    texture_resource_t* tmp_texture_resource = NULL;

    texture_pixel_layout_t pixel_layout = { 0 };
    uint8_t* tmp_pixels = NULL;

    texture_gpu_config_t gpu_config;

    uint16_t tmp_texture_id = 0;
    bool exists = false;

    // 入力値検証
    IF_ARG_NULL_GOTO_CLEANUP(backend_context_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(resource_name_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_texture_id_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = texture_registry_exists(registry_, resource_name_, &exists);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("texture_pipeline_import_from_solid_color(%s) - texture_registry_exists failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }
    if(exists) {
        ret_resource_registry = texture_registry_acquire(registry_, resource_name_, &tmp_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_pipeline_import_from_solid_color(%s) - texture_registry_acquire failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
    } else {
        ret = solid_color_texture_generate(red_, green_, blue_, &pixel_layout, &tmp_pixels);
        if(RESOURCE_PIPELINE_SUCCESS != ret) {
            ERROR_MESSAGE("texture_pipeline_import_from_solid_color(%s) - solid_color_texture_generate failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }

        // GPU側リソース生成
        if(3 == pixel_layout.channel_count) {
            gpu_config.format = TEXTURE_FORMAT_RGB8;
        } else if(4 == pixel_layout.channel_count) {
            gpu_config.format = TEXTURE_FORMAT_RGBA8;
        } else {
            ret = RESOURCE_PIPELINE_RUNTIME_ERROR;
            ERROR_MESSAGE("texture_pipeline_import_from_solid_color(%s) - Invalid texture channel count.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
        gpu_config.mag_filter_config = TEXTURE_MAG_FILTER_CONFIG_NEAREST;
        gpu_config.min_filter_config = TEXTURE_MIN_FILTER_CONFIG_NEAREST;
        gpu_config.wrap_config_s_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
        gpu_config.wrap_config_t_axis = TEXTURE_WRAP_CONFIG_CLAMP_TO_EDGE;
        ret_texture = texture_resource_create(backend_context_, &gpu_config, pixel_layout.width, pixel_layout.height, tmp_pixels, &tmp_texture_resource);
        if(TEXTURE_SUCCESS != ret_texture) {
            ret = resource_pipeline_result_convert_texture(ret_texture);
            ERROR_MESSAGE("texture_pipeline_import_from_solid_color(%s) - texture_resource_create failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
        general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);

        // Registry登録(tmp_texture_resourceはregistry側にmoveされる)
        ret_resource_registry = texture_registry_register(registry_, resource_name_, &tmp_texture_resource, &tmp_texture_id);
        if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
            ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
            ERROR_MESSAGE("texture_pipeline_import_from_solid_color(%s) - texture_registry_register failed.", resource_pipeline_result_to_str(ret));
            goto cleanup;
        }
    }

    *out_texture_id_ = tmp_texture_id;

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(RESOURCE_PIPELINE_DATA_CORRUPTED == ret) {
        return ret;
    }
    if(RESOURCE_PIPELINE_SUCCESS != ret) {
        if(NULL != tmp_pixels) {
            general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        }
        texture_resource_destroy(&tmp_texture_resource);
    }
    return ret;
}

resource_pipeline_result_t texture_pipeline_release(texture_registry_t* registry_, uint16_t texture_id_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    resource_registry_result_t ret_resource_registry = RESOURCE_REGISTRY_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(registry_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);

    ret_resource_registry = texture_registry_release(registry_, texture_id_);
    if(RESOURCE_REGISTRY_SUCCESS != ret_resource_registry) {
        ret = resource_pipeline_result_convert_resource_registry(ret_resource_registry);
        ERROR_MESSAGE("texture_pipeline_release(%s) - texture_registry_release failed.", resource_pipeline_result_to_str(ret));
        goto cleanup;
    }

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    return ret;
}

/**
 * @brief 指定RGB値から32 x 32 PixelのRGB8 Pixel Dataを生成する。
 *
 * @param[in] red_ Red Channel値
 * @param[in] green_ Green Channel値
 * @param[in] blue_ Blue Channel値
 * @param[out] out_layout_ Pixel Layoutの格納先
 * @param[out] out_pixels_ 生成したPixel Dataの格納先
 *
 * @pre out_layout_は書き込み可能であること。
 * @pre out_pixels_は非NULLであり、*out_pixels_はNULLであること。
 *
 * @post 成功時、Pixel Layoutを出力し、Pixel Dataの所有権をcallerへ移譲する。
 * @post 失敗時、出力先は変更されない。
 * @post callerはPixel DataをGENERAL_ALLOCATOR_MEMORY_TAG_TEXTUREで解放する責務を持つ。
 *
 * @retval RESOURCE_PIPELINE_SUCCESS 生成成功
 * @retval RESOURCE_PIPELINE_INVALID_ARGUMENT 引数不正
 * @retval RESOURCE_PIPELINE_BAD_OPERATION 出力先がNULLでない、またはAllocator未初期化
 * @retval RESOURCE_PIPELINE_NO_MEMORY メモリ確保失敗
 * @retval RESOURCE_PIPELINE_OVERFLOW 算術Overflow
 * @retval RESOURCE_PIPELINE_LIMIT_EXCEEDED Allocatorの使用可能範囲上限超過
 * @retval RESOURCE_PIPELINE_DATA_CORRUPTED Allocatorの整合性異常
 * @retval RESOURCE_PIPELINE_UNDEFINED_ERROR 未定義のエラー
 */
static resource_pipeline_result_t solid_color_texture_generate(uint8_t red_, uint8_t green_, uint8_t blue_, texture_pixel_layout_t* out_layout_, uint8_t** out_pixels_) {
    resource_pipeline_result_t ret = RESOURCE_PIPELINE_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    const int32_t tmp_width = 32;
    const int32_t tmp_height = 32;
    const size_t pixel_size = (size_t)tmp_width * (size_t)tmp_height * (size_t)3;
    uint8_t* tmp_pixels = NULL;
    size_t pixel_count = 0;

    IF_ARG_NULL_GOTO_CLEANUP(out_layout_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(out_pixels_, ret, RESOURCE_PIPELINE_INVALID_ARGUMENT);
    IF_ARG_NOT_NULL_GOTO_CLEANUP(*out_pixels_, ret, RESOURCE_PIPELINE_BAD_OPERATION);

    ret_general_allocator = general_allocator_allocate(pixel_size, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE, (void**)&tmp_pixels);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = resource_pipeline_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("solid_color_texture_generate(%s) - general_allocator_allocate failed.", resource_pipeline_result_to_str(ret));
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

    ret = RESOURCE_PIPELINE_SUCCESS;

cleanup:
    if(NULL != tmp_pixels) {
        general_allocator_free((void**)&tmp_pixels, GENERAL_ALLOCATOR_MEMORY_TAG_TEXTURE);
        tmp_pixels = NULL;
    }
    return ret;
}
