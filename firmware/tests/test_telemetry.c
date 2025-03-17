#include "test_util.h"

#include "telemetry.h"

#include <string.h>

static void fill_frame(tel_frame_t *frame, uint8_t type, uint16_t seq)
{
    memset(frame, 0, sizeof(*frame));
    frame->type = type;
    frame->seq = seq;
    frame->flags = TEL_FLAG_ACK_REQUIRED;
    frame->payload_len = 5;
    frame->payload[0] = 0x01;
    frame->payload[1] = 0x00;
    frame->payload[2] = 0x02;
    frame->payload[3] = 0x00;
    frame->payload[4] = 0xFF;
}

void test_crc(void)
{
    const uint8_t check[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(tel_crc16(check, sizeof(check)) == 0x29B1u);
    CHECK(tel_crc16(NULL, 0) == 0xFFFFu);
    CHECK(tel_crc16(check, 0) == 0xFFFFu);
}

void test_cobs(void)
{
    uint8_t encoded[700];
    uint8_t decoded[700];
    uint8_t zeros[3] = {0, 0, 0};
    uint8_t input[600];
    uint8_t roundtrip[700];
    uint8_t bad[1] = {0x00};
    size_t n;
    size_t i;
    int out;
    uint32_t state = 0x12345678u;

    n = tel_cobs_encode(zeros, sizeof(zeros), encoded, sizeof(encoded));
    CHECK(n == 4);
    CHECK(encoded[0] == 0x01 && encoded[1] == 0x01 && encoded[2] == 0x01
          && encoded[3] == 0x01);
    out = tel_cobs_decode(encoded, n, decoded, sizeof(decoded));
    CHECK(out == 3);
    CHECK(decoded[0] == 0 && decoded[1] == 0 && decoded[2] == 0);

    for (i = 0; i < sizeof(input); ++i) {
        state = state * 1664525u + 1013904223u;
        input[i] = (uint8_t)(state >> 24);
        if ((i % 17u) == 0u) {
            input[i] = 0;
        }
    }
    n = tel_cobs_encode(input, sizeof(input), encoded, sizeof(encoded));
    CHECK(n > 0);
    out = tel_cobs_decode(encoded, n, roundtrip, sizeof(roundtrip));
    CHECK(out == (int)sizeof(input));
    CHECK(memcmp(input, roundtrip, sizeof(input)) == 0);

    CHECK(tel_cobs_decode(bad, 1, decoded, sizeof(decoded)) == -1);
    CHECK(tel_cobs_decode(encoded, 1, decoded, sizeof(decoded)) <= 0);
    CHECK(tel_cobs_encode(NULL, 1, encoded, sizeof(encoded)) == 0);
    CHECK(tel_cobs_encode(input, 1, encoded, 0) == 0);
}

void test_frame_roundtrip(void)
{
    tel_frame_t frame;
    tel_frame_t decoded;
    uint8_t encoded[TEL_MAX_ENCODED + 1];
    size_t n;

    fill_frame(&frame, TEL_TYPE_COMMAND, 0x1234);
    n = tel_frame_encode(&frame, encoded, sizeof(encoded));
    CHECK(n > 0);
    CHECK(encoded[n - 1] == 0);

    CHECK(tel_frame_decode(encoded, n - 1, &decoded) == 0);
    CHECK(decoded.type == frame.type);
    CHECK(decoded.seq == frame.seq);
    CHECK(decoded.flags == frame.flags);
    CHECK(decoded.payload_len == frame.payload_len);
    CHECK(memcmp(decoded.payload, frame.payload, frame.payload_len) == 0);

    encoded[3] ^= 0x01;
    CHECK(tel_frame_decode(encoded, n - 1, &decoded) == -1);
    encoded[3] ^= 0x01;
    encoded[0] = 0x00;
    CHECK(tel_frame_decode(encoded, n - 1, &decoded) == -1);
    CHECK(tel_frame_decode(encoded, 3, &decoded) == -1);
}

void test_stream(void)
{
    tel_stream_t stream;
    tel_frame_t frame;
    tel_frame_t decoded;
    uint8_t encoded[TEL_MAX_ENCODED + 1];
    uint8_t noise[] = {0x11, 0x22, 0x00, 0x33};
    size_t n;
    size_t i;
    int rc;

    tel_stream_init(&stream);
    fill_frame(&frame, TEL_TYPE_DEPTH, 7);

    n = tel_frame_encode(&frame, encoded, sizeof(encoded));
    CHECK(n > 0);

    for (i = 0; i < sizeof(noise); ++i) {
        CHECK(tel_stream_feed(&stream, noise[i], &decoded) <= 0);
    }
    /* Discard the residual garbage byte before the first real frame. */
    CHECK(tel_stream_feed(&stream, 0x00, &decoded) <= 0);

    for (i = 0; i < n; ++i) {
        rc = tel_stream_feed(&stream, encoded[i], &decoded);
        CHECK(rc == (i + 1u == n ? 1 : 0));
    }
    CHECK(decoded.type == TEL_TYPE_DEPTH);
    CHECK(stream.frames == 1);
    CHECK(stream.errors >= 1);

    /* Two frames back to back. */
    for (i = 0; i < n; ++i) {
        tel_stream_feed(&stream, encoded[i], &decoded);
    }
    for (i = 0; i < n; ++i) {
        tel_stream_feed(&stream, encoded[i], &decoded);
    }
    CHECK(stream.frames == 3);
}

void test_payloads(void)
{
    uint8_t buffer[64];
    tel_depth_t depth;
    tel_depth_t depth_out;
    tel_gnss_t gnss;
    tel_gnss_t gnss_out;
    tel_status_t status;
    tel_status_t status_out;
    tel_event_t event;
    tel_event_t event_out;
    tel_command_t command;
    tel_command_t command_out;
    tel_ack_t ack;
    tel_ack_t ack_out;

    memset(&depth, 0, sizeof(depth));
    depth.timestamp_us = 1735689600000000ULL;
    depth.depth_m = 12.345f;
    depth.raw_depth_m = 12.401f;
    depth.pressure_mbar = 2224.0f;
    depth.air_pressure_mbar = 1013.2f;
    depth.water_temp_c = 17.25f;
    depth.quality = 0.94f;
    depth.flags = 0x0001;
    CHECK(tel_pack_depth(&depth, buffer, sizeof(buffer)) == 34);
    CHECK(tel_unpack_depth(buffer, 34, &depth_out) == 0);
    CHECK(depth_out.timestamp_us == depth.timestamp_us);
    CHECK_NEAR(depth_out.depth_m, depth.depth_m, 1e-6f);
    CHECK_NEAR(depth_out.quality, depth.quality, 1e-6f);
    CHECK(depth_out.flags == depth.flags);
    CHECK(tel_unpack_depth(buffer, 33, &depth_out) == -1);

    memset(&gnss, 0, sizeof(gnss));
    gnss.timestamp_us = 1735689600000000ULL;
    gnss.latitude_deg = 31.230416;
    gnss.longitude_deg = 121.473701;
    gnss.altitude_msl_m = 4.5f;
    gnss.horizontal_accuracy_m = 0.021f;
    gnss.vertical_accuracy_m = 0.034f;
    gnss.fix_type = 4;
    gnss.satellites = 28;
    CHECK(tel_pack_gnss(&gnss, buffer, sizeof(buffer)) == 40);
    CHECK(tel_unpack_gnss(buffer, 40, &gnss_out) == 0);
    CHECK_NEAR(gnss_out.latitude_deg, gnss.latitude_deg, 1e-9);
    CHECK_NEAR(gnss_out.longitude_deg, gnss.longitude_deg, 1e-9);
    CHECK(gnss_out.fix_type == 4);
    CHECK(gnss_out.satellites == 28);

    memset(&status, 0, sizeof(status));
    status.uptime_ms = 123456;
    status.mission_state = 4;
    status.battery_mv = 24300;
    status.rssi_dbm = -87;
    status.cpu_temp_c = 42;
    status.samples = 5000;
    status.rejected = 12;
    status.winch_line_m = 12.4f;
    status.error_flags = TEL_ERROR_LOW_BATTERY;
    CHECK(tel_pack_status(&status, buffer, sizeof(buffer)) == 28);
    CHECK(tel_unpack_status(buffer, 28, &status_out) == 0);
    CHECK(status_out.uptime_ms == status.uptime_ms);
    CHECK(status_out.rssi_dbm == -87);
    CHECK(status_out.cpu_temp_c == 42);
    CHECK(status_out.error_flags == status.error_flags);

    memset(&event, 0, sizeof(event));
    event.timestamp_us = 1735689600000000ULL;
    event.code = TEL_EVENT_BOTTOM_REACHED;
    event.severity = 0;
    event.argument = 12.4f;
    CHECK(tel_pack_event(&event, buffer, sizeof(buffer)) == 16);
    CHECK(tel_unpack_event(buffer, 16, &event_out) == 0);
    CHECK(event_out.code == event.code);
    CHECK_NEAR(event_out.argument, event.argument, 1e-6f);

    command.command_id = TEL_CMD_START_MISSION;
    command.arg0 = 12.0f;
    command.arg1 = 5.0f;
    CHECK(tel_pack_command(&command, buffer, sizeof(buffer)) == 9);
    CHECK(tel_unpack_command(buffer, 9, &command_out) == 0);
    CHECK(command_out.command_id == TEL_CMD_START_MISSION);
    CHECK_NEAR(command_out.arg0, 12.0f, 1e-6f);

    ack.acked_seq = 0x1234;
    ack.result = TEL_ACK_OK;
    CHECK(tel_pack_ack(&ack, buffer, sizeof(buffer)) == 4);
    CHECK(tel_unpack_ack(buffer, 4, &ack_out) == 0);
    CHECK(ack_out.acked_seq == 0x1234);
}

void test_golden_frame(void)
{
    static const uint8_t golden[47] = {
        0x09, 0xA5, 0x5A, 0x01, 0x03, 0x01, 0x34, 0x12, 0x22, 0x01, 0x07, 0x60,
        0x0C, 0xBA, 0x99, 0x2A, 0x06, 0x09, 0x1F, 0x85, 0x45, 0x41, 0x7F, 0x6A,
        0x46, 0x41, 0x01, 0x07, 0x0B, 0x45, 0xCD, 0x4C, 0x7D, 0x44, 0x01, 0x08,
        0x8A, 0x41, 0xD7, 0xA3, 0x70, 0x3F, 0x01, 0x03, 0x16, 0x78, 0x00,
    };
    tel_frame_t frame;
    tel_depth_t depth;
    uint8_t encoded[TEL_MAX_ENCODED + 1];
    size_t payload_len;
    size_t n;
    size_t i;

    memset(&depth, 0, sizeof(depth));
    depth.timestamp_us = 1735689600000000ULL;
    depth.depth_m = 12.345f;
    depth.raw_depth_m = 12.401f;
    depth.pressure_mbar = 2224.0f;
    depth.air_pressure_mbar = 1013.2f;
    depth.water_temp_c = 17.25f;
    depth.quality = 0.94f;
    depth.flags = 0x0001;

    memset(&frame, 0, sizeof(frame));
    frame.type = TEL_TYPE_DEPTH;
    frame.flags = TEL_FLAG_ACK_REQUIRED;
    frame.seq = 0x1234;
    payload_len = tel_pack_depth(&depth, frame.payload, sizeof(frame.payload));
    frame.payload_len = (uint16_t)payload_len;

    n = tel_frame_encode(&frame, encoded, sizeof(encoded));
    CHECK(n == sizeof(golden));
    for (i = 0; i < n && i < sizeof(golden); ++i) {
        CHECK(encoded[i] == golden[i]);
    }
}
