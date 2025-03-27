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

static void send_hello(app_t *app)
{
    tel_hello_t hello;
    uint8_t payload[12];
    size_t length;

    hello.version = FW_VERSION;
    hello.build = FW_BUILD;
    hello.device_id = FW_DEVICE_ID;
    hello.capabilities = FW_CAPABILITIES;
    length = tel_pack_hello(&hello, payload, sizeof(payload));
    send_frame(app, TEL_TYPE_HELLO, 0, next_seq(&app->seq_hello), payload, length);
}

static void send_ack(app_t *app, uint16_t acked_seq, uint8_t result)
{
    tel_ack_t ack;
    uint8_t payload[4];
    size_t length;

    ack.acked_seq = acked_seq;
    ack.result = result;
    length = tel_pack_ack(&ack, payload, sizeof(payload));
    send_frame(app, TEL_TYPE_ACK, 0, next_seq(&app->seq_ack), payload, length);
}

static void send_heartbeat(app_t *app, uint64_t now_mono)
{
    tel_heartbeat_t heartbeat;
    uint8_t payload[9];
    size_t length;

    heartbeat.uptime_ms = (uint32_t)(now_mono / 1000u);
    heartbeat.mission_state = (uint8_t)app->mission.state;
    heartbeat.battery_mv = app->battery_mv;
    heartbeat.rssi_dbm = platform_rssi_dbm();
    length = tel_pack_heartbeat(&heartbeat, payload, sizeof(payload));
    send_frame(app, TEL_TYPE_HEARTBEAT, 0, next_seq(&app->seq_heartbeat),
               payload, length);
}

static void send_status(app_t *app, uint64_t now_mono)
{
    tel_status_t status;
    uint8_t payload[28];
    size_t length;

    status.uptime_ms = (uint32_t)(now_mono / 1000u);
    status.mission_state = (uint8_t)app->mission.state;
    status.battery_mv = app->battery_mv;
    status.rssi_dbm = platform_rssi_dbm();
    status.cpu_temp_c = platform_cpu_temp_c();
    status.samples = app->depth.pipeline.samples;
    status.rejected = app->depth.pipeline.rejected;
    status.winch_line_m = app->line_m;
    status.error_flags = app->error_flags;
    length = tel_pack_status(&status, payload, sizeof(payload));
    send_frame(app, TEL_TYPE_STATUS, 0, next_seq(&app->seq_status), payload, length);
}

static void send_depth(app_t *app)
{
    uint8_t payload[34];
    size_t length;

    if (!app->depth.valid) {
        return;
    }
    length = tel_pack_depth(&app->depth.latest, payload, sizeof(payload));
    send_frame(app, TEL_TYPE_DEPTH, 0, next_seq(&app->seq_depth), payload, length);
}

static void send_gnss(app_t *app)
{
    tel_gnss_t gnss;
    uint8_t payload[40];
    size_t length;

    memset(&gnss, 0, sizeof(gnss));
    gnss.timestamp_us = platform_epoch_us();
    gnss.latitude_deg = app->gnss.latitude_deg;
    gnss.longitude_deg = app->gnss.longitude_deg;
    gnss.altitude_msl_m = app->gnss.altitude_msl_m;
    gnss.horizontal_accuracy_m = app->gnss.fix_quality >= 4 ? 0.021f : 0.8f;
    gnss.vertical_accuracy_m = app->gnss.fix_quality >= 4 ? 0.034f : 1.2f;
    gnss.fix_type = app->gnss.fix_quality;
    gnss.satellites = app->gnss.satellites;

    length = tel_pack_gnss(&gnss, payload, sizeof(payload));
    send_frame(app, TEL_TYPE_GNSS, 0, next_seq(&app->seq_gnss), payload, length);
}

static void send_mission_events(app_t *app)
{
    mission_event_t event;
    tel_event_t wire;
    uint8_t payload[16];
    size_t length;

    while (mission_pop_event(&app->mission, &event)) {
        wire.timestamp_us = platform_epoch_us();
        wire.code = event.code;
        wire.severity = event.severity;
        wire.argument = event.argument;
        length = tel_pack_event(&wire, payload, sizeof(payload));
        send_frame(app, TEL_TYPE_EVENT, TEL_FLAG_PRIORITY,
                   next_seq(&app->seq_event), payload, length);
    }
}

static void update_error_flags(app_t *app)
{
    uint32_t flags = 0;

    if (app->winch.fault != 0) {
        flags |= TEL_ERROR_WINCH_STALL;
    }
    if (app->mission.fault_code == 11) {
        flags |= TEL_ERROR_LOW_BATTERY;
    }
    if (app->gnss.fix_quality < 4) {
        flags |= TEL_ERROR_RTK;
    }
    if (app->sensor_errors > 0) {
        flags |= TEL_ERROR_WATER_SENSOR;
    }
    app->error_flags = flags;
}

static uint8_t execute_command(app_t *app, const tel_command_t *command, uint64_t now_us)
{
    float arg0 = command->arg0;
    float arg1 = command->arg1;

    switch (command->command_id) {
    case TEL_CMD_START_MISSION:
        if (!isfinite(arg0) || !isfinite(arg1)) {
            return TEL_ACK_INVALID_ARGUMENT;
        }
        if (mission_start(&app->mission, arg0, arg1, now_us) != 0) {
            return TEL_ACK_BUSY;
        }
        return TEL_ACK_OK;

    case TEL_CMD_STOP_MISSION:
        return mission_stop(&app->mission, now_us) == 0 ? TEL_ACK_OK
                                                        : TEL_ACK_INVALID_ARGUMENT;

    case TEL_CMD_DEPLOY:
        if (!isfinite(arg0) || arg0 < 0.2f) {
            return TEL_ACK_INVALID_ARGUMENT;
        }
        if (app->mission.state == MISSION_IDLE
            || app->mission.state == MISSION_COMPLETE) {
            if (mission_start(&app->mission, arg0, app->mission.measure_time_s,
                              now_us) != 0) {
                return TEL_ACK_BUSY;
            }
            return TEL_ACK_OK;
        }
        return TEL_ACK_BUSY;

    case TEL_CMD_RETRACT:
        return mission_stop(&app->mission, now_us) == 0 ? TEL_ACK_OK : TEL_ACK_BUSY;

    case TEL_CMD_ZERO_CALIBRATE:
        if (!app->depth.valid || !isfinite(arg0)) {
            return TEL_ACK_HARDWARE_FAULT;
        }
        app->depth.pipeline.config.calibration.c0 += arg0 - app->depth.latest.depth_m;
        depth_pipeline_reset(&app->depth.pipeline);
        {
            mission_event_t event;
            tel_event_t wire;
            uint8_t payload[16];
            size_t length;
            event.code = TEL_EVENT_ZERO_CALIBRATED;
            event.severity = 0;
            event.argument = arg0;
            wire.timestamp_us = platform_epoch_us();
            wire.code = event.code;
            wire.severity = event.severity;
            wire.argument = event.argument;
            length = tel_pack_event(&wire, payload, sizeof(payload));
            send_frame(app, TEL_TYPE_EVENT, TEL_FLAG_PRIORITY,
                       next_seq(&app->seq_event), payload, length);
        }
        return TEL_ACK_OK;

    case TEL_CMD_SET_SALINITY:
        if (!isfinite(arg0) || arg0 < 0.0f || arg0 > 40.0f) {
            return TEL_ACK_INVALID_ARGUMENT;
        }
        app->depth.pipeline.config.medium.salinity_ppt = arg0;
        return TEL_ACK_OK;

    case TEL_CMD_REQUEST_STATUS:
        send_status(app, now_us);
        return TEL_ACK_OK;

    case TEL_CMD_ABORT:
        mission_abort(&app->mission, now_us);
        winch_stop(&app->winch);
        platform_winch_set_pwm(0.0f);
        return TEL_ACK_OK;

    case TEL_CMD_CLEAR_FAULT:
        if (mission_clear_fault(&app->mission, now_us) != 0) {
            return TEL_ACK_BUSY;
        }
        app->winch.fault = 0;
        app->winch.stall_ms = 0;
        app->winch.integral = 0.0f;
        app->error_flags = 0;
        return TEL_ACK_OK;

    case TEL_CMD_SET_TARGET_LINE:
        if (!isfinite(arg0) || arg0 < 0.2f || arg0 > 29.5f) {
            return TEL_ACK_INVALID_ARGUMENT;
        }
        app->mission.target_line_m = arg0;
        return TEL_ACK_OK;

    case TEL_CMD_SET_MEASURE_TIME:
        if (!isfinite(arg0) || arg0 < 1.0f || arg0 > 60.0f) {
            return TEL_ACK_INVALID_ARGUMENT;
        }
        app->mission.measure_time_s = arg0;
        return TEL_ACK_OK;

    case TEL_CMD_SET_SETTLE_TIME:
        if (!isfinite(arg0) || arg0 < 1.0f || arg0 > 30.0f) {
            return TEL_ACK_INVALID_ARGUMENT;
        }
        app->mission.settle_time_s = arg0;
        return TEL_ACK_OK;

    default:
        return TEL_ACK_UNKNOWN_COMMAND;
    }
}

static void handle_frame(app_t *app, const tel_frame_t *frame, uint64_t now_us)
{
    tel_command_t command;
    uint8_t result;

    if (frame->type != TEL_TYPE_COMMAND) {
        return;
    }
    if (tel_unpack_command(frame->payload, frame->payload_len, &command) != 0) {
        send_ack(app, frame->seq, TEL_ACK_INVALID_ARGUMENT);
        return;
    }

    if (app->has_last_command && frame->seq == app->last_command_seq) {
        send_ack(app, frame->seq, app->last_command_result);
        return;
    }

    result = execute_command(app, &command, now_us);
    app->has_last_command = true;
    app->last_command_seq = frame->seq;
    app->last_command_result = result;

    if ((frame->flags & TEL_FLAG_ACK_REQUIRED) != 0u) {
        send_ack(app, frame->seq, result);
    }
}

static void poll_link(app_t *app, uint64_t now_us)
{
    uint8_t buffer[128];
    int received;
    int i;
    tel_frame_t frame;
    int status;

    received = platform_link_read(buffer, sizeof(buffer), 0);
    if (received <= 0) {
        return;
    }

    for (i = 0; i < received; ++i) {
        status = tel_stream_feed(&app->rx, buffer[i], &frame);
        if (status == 1) {
            handle_frame(app, &frame, now_us);
        }
    }
}

static void update_winch(app_t *app)
{
    float target = 0.0f;
    float pwm = 0.0f;
    int status;

    if (app->mission.state == MISSION_DEPLOYING
        || app->mission.state == MISSION_SETTLING
        || app->mission.state == MISSION_MEASURING) {
        target = app->mission.target_line_m;
    }

    winch_set_target(&app->winch, target);
    status = winch_update(&app->winch, app->line_m, platform_winch_current_a(),
                          0.02f, &pwm);
    if (status != 0) {
        app->error_flags |= TEL_ERROR_WINCH_STALL;
    }
    platform_winch_set_pwm(pwm);
}

static void sample_sensors(app_t *app)
{
    float water_mbar;
    float air_mbar;
    float temperature_c;

    if (platform_sensor_read(&water_mbar, &air_mbar, &temperature_c) != 0) {
        app->sensor_errors++;
        app->error_flags |= TEL_ERROR_WATER_SENSOR;
        return;
    }

    if (depth_service_push(&app->depth, water_mbar, air_mbar, temperature_c,
                           platform_epoch_us(), &app->gnss) != 0) {
        app->sensor_errors++;
        app->error_flags |= TEL_ERROR_WATER_SENSOR;
        return;
    }
}

static void init_gnss(nmea_fix_t *gnss)
{
    memset(gnss, 0, sizeof(*gnss));
    gnss->valid = true;
    gnss->fix_quality = 4;
    gnss->satellites = 28;
    gnss->latitude_deg = 31.230416;
    gnss->longitude_deg = 121.473701;
    gnss->altitude_msl_m = 4.5f;
    gnss->hdop = 0.6f;
}

int main(int argc, char **argv)
{
    app_t app;
    depth_pipeline_config_t config;
    uint64_t now_mono;
    bool auto_start = false;
    bool auto_started = false;
    int duration_s = 0;
    int i;

    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--auto") == 0) {
            auto_start = true;
        } else if (strcmp(argv[i], "--duration") == 0 && i + 1 < argc) {
            duration_s = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--help") == 0) {
            printf("usage: aerodepth-sim [--auto] [--duration seconds]\n");
            printf("TCP port is taken from AERODEPTH_PORT (default %d).\n",
                   FW_TCP_PORT);
            return 0;
        }
    }

    memset(&app, 0, sizeof(app));
    if (platform_init() != 0) {
        platform_log("platform init failed");
        return 1;
    }

    depth_pipeline_config_default(&config);
    config.medium.salinity_ppt = 0.0f;
    config.calibration.t_ref_c = FW_CAL_T_REF_C;
    config.calibration.c0 = FW_CAL_C0;
    config.calibration.c1 = FW_CAL_C1;
    config.calibration.c2 = FW_CAL_C2;
    config.calibration.c3 = FW_CAL_C3;
    config.stable_hold_ms = 1500;
    depth_service_init(&app.depth, &config, FW_SAMPLE_PERIOD_US);

    mission_init(&app.mission);
    app.mission.target_line_m = FW_DEFAULT_TARGET_LINE_M;
    app.mission.measure_time_s = FW_DEFAULT_MEASURE_S;
    app.mission.settle_time_s = FW_DEFAULT_SETTLE_S;
    app.mission.low_battery_mv = FW_LOW_BATTERY_MV;

    winch_init(&app.winch);
    tel_stream_init(&app.rx);
    init_gnss(&app.gnss);

    app.battery_mv = platform_battery_mv();
    app.start_us = platform_monotonic_us();

    platform_log("AeroDepth payload %u.%u build %u", FW_VERSION >> 8,
                 FW_VERSION & 0xFFu, FW_BUILD);

    for (;;) {
        bool connected;

        now_mono = platform_monotonic_us();

        connected = platform_link_connected();
        if (connected && !app.was_connected) {
            platform_log("ground station connected");
            send_hello(&app);
            send_status(&app, now_mono);
        }
        app.was_connected = connected;

        if (connected) {
            poll_link(&app, now_mono);
        }

        if (app.last_sample_us == 0
            || now_mono - app.last_sample_us >= FW_SAMPLE_PERIOD_US) {
            sample_sensors(&app);
            app.last_sample_us = now_mono;
        }

        app.line_m = platform_winch_line_m();
        app.battery_mv = platform_battery_mv();
        update_winch(&app);

        {
            mission_inputs_t inputs;
            inputs.line_m = app.line_m;
            inputs.depth_m = app.depth.latest.depth_m;
            inputs.depth_stable = app.depth.valid
                                  && (app.depth.latest.flags & 0x0001u) != 0u;
            inputs.winch_stall = app.winch.fault != 0;
            inputs.battery_mv = app.battery_mv;
            mission_update(&app.mission, &inputs, now_mono);
        }

        send_mission_events(&app);
        update_error_flags(&app);

        if (auto_start && connected && !auto_started) {
            if (mission_start(&app.mission, FW_DEFAULT_TARGET_LINE_M,
                              FW_DEFAULT_MEASURE_S, now_mono) == 0) {
                auto_started = true;
            }
        }

        if (connected
            && now_mono - app.last_depth_tx_us >= FW_DEPTH_PERIOD_US) {
            send_depth(&app);
            app.last_depth_tx_us = now_mono;
        }
        if (connected
            && now_mono - app.last_gnss_tx_us >= FW_GNSS_PERIOD_US) {
            send_gnss(&app);
            app.last_gnss_tx_us = now_mono;
        }
        if (connected
            && now_mono - app.last_status_tx_us >= FW_STATUS_PERIOD_US) {
            send_status(&app, now_mono);
            app.last_status_tx_us = now_mono;
        }
        if (connected
            && now_mono - app.last_heartbeat_tx_us >= FW_HEARTBEAT_PERIOD_US) {
            send_heartbeat(&app, now_mono);
            app.last_heartbeat_tx_us = now_mono;
        }

        if (duration_s > 0
            && now_mono - app.start_us >= (uint64_t)duration_s * 1000000ULL) {
            break;
        }

        platform_sleep_ms(20);
    }

    platform_shutdown();
    return 0;
}
