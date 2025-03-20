#include "calibration_default.h"
#include "depth_service.h"
#include "dji_link.h"
#include "fw_config.h"
#include "mission.h"
#include "platform.h"
#include "telemetry.h"
#include "winch.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    depth_service_t depth;
    mission_t mission;
    winch_controller_t winch;
    tel_stream_t rx;
    nmea_fix_t gnss;

    uint16_t seq_hello;
    uint16_t seq_heartbeat;
    uint16_t seq_depth;
    uint16_t seq_gnss;
    uint16_t seq_status;
    uint16_t seq_event;
    uint16_t seq_ack;

    uint64_t last_sample_us;
    uint64_t last_depth_tx_us;
    uint64_t last_status_tx_us;
    uint64_t last_gnss_tx_us;
    uint64_t last_heartbeat_tx_us;
    uint64_t start_us;

    uint16_t last_command_seq;
    uint8_t last_command_result;
    bool has_last_command;
    bool was_connected;

    uint32_t sensor_errors;
    uint32_t error_flags;
    uint16_t battery_mv;
    float line_m;
} app_t;

static uint16_t next_seq(uint16_t *counter)
{
    uint16_t value = *counter;
    (*counter)++;
    return value;
}

static void send_frame(app_t *app,
                       uint8_t type,
                       uint8_t flags,
                       uint16_t seq,
                       const uint8_t *payload,
                       size_t payload_length)
{
    tel_frame_t frame;
    uint8_t encoded[TEL_MAX_ENCODED + 1];
    size_t length;

    (void)app;
    if (payload_length > TEL_MAX_PAYLOAD) {
        return;
    }

    memset(&frame, 0, sizeof(frame));
    frame.type = type;
    frame.flags = flags;
    frame.seq = seq;
    frame.payload_len = (uint16_t)payload_length;
    if (payload_length > 0) {
        memcpy(frame.payload, payload, payload_length);
    }

    length = tel_frame_encode(&frame, encoded, sizeof(encoded));
    if (length > 0) {
        (void)platform_link_write(encoded, length);
    }
}
