#ifndef SCSSDK_TELEMETRY_EVENT_H
#define SCSSDK_TELEMETRY_EVENT_H

#include "scssdk.h"

SCSSDK_HEADER

typedef scs_u32_t scs_event_t;

const scs_event_t SCS_TELEMETRY_EVENT_invalid      = 0;

const scs_event_t SCS_TELEMETRY_EVENT_frame_start  = 1;

const scs_event_t SCS_TELEMETRY_EVENT_frame_end    = 2;

const scs_event_t SCS_TELEMETRY_EVENT_paused       = 3;

const scs_event_t SCS_TELEMETRY_EVENT_started      = 4;

const scs_event_t SCS_TELEMETRY_EVENT_configuration = 5;

const scs_event_t SCS_TELEMETRY_EVENT_gameplay     = 6;

const scs_u32_t SCS_TELEMETRY_FRAME_START_FLAG_timer_restart    = 0x00000001;

struct scs_telemetry_frame_start_t
{

        scs_u32_t               flags;

        scs_u32_t               _padding;

        scs_timestamp_t         render_time;

        scs_timestamp_t         simulation_time;

        scs_timestamp_t         paused_simulation_time;
};

scs_check_size(scs_telemetry_frame_start_t, 32, 32);

struct scs_telemetry_configuration_t
{

        scs_string_t             id;

        const scs_named_value_t *attributes;
};

scs_check_size(scs_telemetry_configuration_t, 8, 16);

struct scs_telemetry_gameplay_event_t
{

        scs_string_t             id;

        const scs_named_value_t *attributes;
};

scs_check_size(scs_telemetry_gameplay_event_t, 8, 16);

typedef SCSAPI_VOID_FPTR(scs_telemetry_event_callback_t)(const scs_event_t event, const void *const event_info, const scs_context_t context);

typedef SCSAPI_RESULT_FPTR(scs_telemetry_register_for_event_t)(const scs_event_t event, const scs_telemetry_event_callback_t callback, const scs_context_t context);

typedef SCSAPI_RESULT_FPTR(scs_telemetry_unregister_from_event_t)(const scs_event_t event);

SCSSDK_FOOTER

#endif
