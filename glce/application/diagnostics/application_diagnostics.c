#include "application/diagnostics/application_diagnostics.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "engine/base/choco_macros.h"
#include "engine/base/choco_message.h"

#include "engine/memory/cpu_allocators/general_allocator/general_allocator.h"
#include "engine/memory/cpu_allocators/subsystem_allocator/subsystem_allocator.h"

#include "engine/systems/platform_system/core/platform_system_types.h"
#include "engine/systems/renderer/renderer_frontend/core/renderer_frontend_types.h"
#include "engine/systems/renderer/renderer_frontend/renderer_frontend.h"

#include "application/core/application_types.h"
#include "application/core/application_err_utils.h"
#include "application/event/application_frame_state.h"

static application_result_t general_allocator_report(void);
static application_result_t subsystem_allocator_report(const subsystem_allocator_t* subsystem_allocator_);

static bool config_is_valid(const application_diagnostics_config_t* config_);

application_result_t application_diagnostics_update(const application_diagnostics_config_t* config_, const platform_event_view_t* event_view_, application_frame_state_t* frame_state_) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    bool runtime_status_report_requested = false;
    bool validation_report_requested = false;

    IF_ARG_NULL_GOTO_CLEANUP(config_, ret, APPLICATION_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(event_view_, ret, APPLICATION_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(frame_state_, ret, APPLICATION_INVALID_ARGUMENT);
    if(!config_is_valid(config_)) {
        ret = APPLICATION_INVALID_ARGUMENT;
        ERROR_MESSAGE("application_diagnostics_update(%s) - Provided config_ is not valid.", application_result_to_str(ret));
        goto cleanup;
    }

    for(size_t i = 0; i != event_view_->keyboard_event_count; ++i) {
        if(event_view_->keyboard_events[i].key == config_->runtime_status_report && event_view_->keyboard_events[i].event_args.pressed) {
            runtime_status_report_requested = true;
        }
        if(event_view_->keyboard_events[i].key == config_->validation_report && event_view_->keyboard_events[i].event_args.pressed) {
            validation_report_requested = true;
        }
    }

    frame_state_->runtime_status_report_requested = runtime_status_report_requested;
    frame_state_->validation_report_requested = validation_report_requested;

    ret = APPLICATION_SUCCESS;

cleanup:
    return ret;
}

application_result_t application_diagnostics_runtime_status_report(const subsystem_allocator_t* subsystem_allocator_, renderer_frontend_t* renderer_frontend_) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(subsystem_allocator_, ret, APPLICATION_INVALID_ARGUMENT);
    IF_ARG_NULL_GOTO_CLEANUP(renderer_frontend_, ret, APPLICATION_INVALID_ARGUMENT);

    fprintf(stdout, "============================================================\n");
    fprintf(stdout, " GLCE Runtime Status\n");
    fprintf(stdout, "============================================================\n");

    ret = application_diagnostics_cpu_memory_status_report(subsystem_allocator_);
    if(APPLICATION_SUCCESS != ret) {
        ERROR_MESSAGE("application_diagnostics_runtime_status_report(%s) - application_diagnostics_cpu_memory_status_report failed.", application_result_to_str(ret));
        goto cleanup;
    }

    renderer_frontend_gpu_buffer_status_print(renderer_frontend_);

    fprintf(stdout, "============================================================\n");

    ret = APPLICATION_SUCCESS;

cleanup:
    return ret;
}

application_result_t application_diagnostics_cpu_memory_status_report(const subsystem_allocator_t* subsystem_allocator_) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    IF_ARG_NULL_GOTO_CLEANUP(subsystem_allocator_, ret, APPLICATION_INVALID_ARGUMENT);

    fprintf(stdout, "\n");
    fprintf(stdout, "[Memory]\n");
    fprintf(stdout, "\n");

    ret = general_allocator_report();
    if(APPLICATION_SUCCESS != ret) {
        ERROR_MESSAGE("application_diagnostics_cpu_memory_status_report(%s) - general_allocator_report failed.", application_result_to_str(ret));
        goto cleanup;
    }

    ret = subsystem_allocator_report(subsystem_allocator_);
    if(APPLICATION_SUCCESS != ret) {
        ERROR_MESSAGE("application_diagnostics_cpu_memory_status_report(%s) - subsystem_allocator_report failed.", application_result_to_str(ret));
        goto cleanup;
    }

    ret = APPLICATION_SUCCESS;

cleanup:
    return ret;
}

static application_result_t general_allocator_report(void) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    general_allocator_result_t ret_general_allocator = GENERAL_ALLOCATOR_INVALID_ARGUMENT;

    general_allocator_status_t status = { 0 };
    double pool_size_mib = 0.0;
    double allocated_block_size_mib = 0.0;
    double free_block_size_mib = 0.0;
    double largest_free_block_size_mib = 0.0;
    double max_allocatable_size_mib = 0.0;
    double total_allocated_mib = 0.0;
    double usage_percent = 0.0;

    ret_general_allocator = general_allocator_status_get(&status);
    if(GENERAL_ALLOCATOR_SUCCESS != ret_general_allocator) {
        ret = application_result_convert_general_allocator(ret_general_allocator);
        ERROR_MESSAGE("general_allocator_report(%s) - general_allocator_status_get failed.", application_result_to_str(ret));
        goto cleanup;
    }

    pool_size_mib = (double)status.memory_pool_size / (1024.0 * 1024.0);
    allocated_block_size_mib = (double)status.allocated_block_size / (1024.0 * 1024.0);
    free_block_size_mib = (double)status.free_block_size / (1024.0 * 1024.0);
    largest_free_block_size_mib = (double)status.largest_free_block_size / (1024.0 * 1024.0);
    max_allocatable_size_mib = (double)status.max_allocatable_size / (1024.0 * 1024.0);
    total_allocated_mib = (double)status.total_allocated / (1024.0 * 1024.0);

    if(0 != status.memory_pool_size) {
        usage_percent = ((double)status.allocated_block_size / (double)status.memory_pool_size) * 100.0;
    }

    fprintf(stdout, "  General Allocator\n");
    fprintf(stdout, "    Pool\n");
    fprintf(stdout, "      Size                    : %10.2f MiB\n", pool_size_mib);
    fprintf(stdout, "      Used block size         : %10.2f MiB\n", allocated_block_size_mib);
    fprintf(stdout, "      Free block size         : %10.2f MiB\n", free_block_size_mib);
    fprintf(stdout, "      Usage                   : %10.2f %%\n", usage_percent);

    fprintf(stdout, "\n");
    fprintf(stdout, "    Allocation\n");
    fprintf(stdout, "      Payload allocated       : %10.2f MiB\n", total_allocated_mib);
    fprintf(stdout, "      Allocated blocks        : %10zu\n", status.allocated_block_count);
    fprintf(stdout, "      Free blocks             : %10zu\n", status.free_block_count);
    fprintf(stdout, "      Largest free block      : %10.2f MiB\n", largest_free_block_size_mib);
    fprintf(stdout, "      Max allocatable size     : %10.2f MiB\n", max_allocatable_size_mib);

    fprintf(stdout, "\n");
    fprintf(stdout, "    Memory Tags\n");

    for(size_t i = 0; i != GENERAL_ALLOCATOR_MEMORY_TAG_MAX; ++i) {
        const general_allocator_memory_tag_t memory_tag = (general_allocator_memory_tag_t)i;
        const size_t allocated_bytes = status.memory_tag_allocated[i];
        const char* tag_name = general_allocator_memory_tag_to_str(memory_tag);

        if(allocated_bytes >= MIB) {
            fprintf(stdout, "      %-16s : %12.2f MiB\n", tag_name, (double)allocated_bytes / MIB);
        } else if(allocated_bytes >= KIB) {
            fprintf(stdout, "      %-16s : %12.2f KiB\n", tag_name, (double)allocated_bytes / KIB);
        } else {
            fprintf(stdout, "      %-16s : %12zu B\n", tag_name, allocated_bytes);
        }
    }

    fprintf(stdout, "\n");

    ret = APPLICATION_SUCCESS;

cleanup:
    return ret;
}

static application_result_t subsystem_allocator_report(const subsystem_allocator_t* subsystem_allocator_) {
    application_result_t ret = APPLICATION_INVALID_ARGUMENT;

    subsystem_allocator_result_t ret_subsystem_allocator = SUBSYSTEM_ALLOCATOR_INVALID_ARGUMENT;

    subsystem_allocator_status_t status = { 0 };
    double pool_size_kib = 0.0;
    double used_size_kib = 0.0;
    double free_size_kib = 0.0;
    double total_allocated_kib = 0.0;
    double usage_percent = 0.0;

    IF_ARG_NULL_GOTO_CLEANUP(subsystem_allocator_, ret, APPLICATION_INVALID_ARGUMENT);

    ret_subsystem_allocator = subsystem_allocator_status_get(subsystem_allocator_, &status);
    if(SUBSYSTEM_ALLOCATOR_SUCCESS != ret_subsystem_allocator) {
        ret = application_result_convert_subsystem_allocator(ret_subsystem_allocator);
        ERROR_MESSAGE("subsystem_allocator_report(%s) - subsystem_allocator_status_get failed.", application_result_to_str(ret));
        goto cleanup;
    }

    pool_size_kib = (double)status.memory_pool_size / 1024.0;
    used_size_kib = (double)status.used_size / 1024.0;
    free_size_kib = (double)status.free_size / 1024.0;
    total_allocated_kib = (double)status.total_allocated / 1024.0;

    if(0 != status.memory_pool_size) {
        usage_percent = ((double)status.used_size / (double)status.memory_pool_size) * 100.0;
    }

    fprintf(stdout, "  Subsystem Allocator\n");
    fprintf(stdout, "    Pool\n");
    fprintf(stdout, "      Size                    : %10.2f KiB\n", pool_size_kib);
    fprintf(stdout, "      Used                    : %10.2f KiB\n", used_size_kib);
    fprintf(stdout, "      Free                    : %10.2f KiB\n", free_size_kib);
    fprintf(stdout, "      Usage                   : %10.2f %%\n", usage_percent);

    fprintf(stdout, "\n");
    fprintf(stdout, "    Allocation\n");
    fprintf(stdout, "      Payload allocated       : %10.2f KiB\n", total_allocated_kib);

    fprintf(stdout, "\n");
    fprintf(stdout, "    Memory Tags\n");

    for(size_t i = 0; i != SUBSYSTEM_ALLOCATOR_MEMORY_TAG_MAX; ++i) {
        const subsystem_allocator_memory_tag_t memory_tag = (subsystem_allocator_memory_tag_t)i;
        const double allocated_kib = (double)status.memory_tag_allocated[i] / 1024.0;
        fprintf(stdout, "      %-23s : %10.2f KiB\n", subsystem_allocator_memory_tag_to_str(memory_tag), allocated_kib);
    }

    fprintf(stdout, "\n");

    ret = APPLICATION_SUCCESS;

cleanup:
    return ret;
}

static bool config_is_valid(const application_diagnostics_config_t* config_) {
    if(NULL == config_) {
        return false;
    }
    if(config_->runtime_status_report >= KEY_CODE_MAX || 0 > (int)config_->runtime_status_report) {
        return false;
    }
    if(config_->validation_report >= KEY_CODE_MAX || 0 > (int)config_->validation_report) {
        return false;
    }
    return true;
}
