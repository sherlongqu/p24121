#include "test_util.h"

#include "dji_link.h"

#include <string.h>

static void pack_i16(uint8_t *out, int value)
{
    int16_t v = (int16_t)value;
    out[0] = (uint8_t)((uint16_t)v & 0xFFu);
    out[1] = (uint8_t)(((uint16_t)v >> 8) & 0xFFu);
}

void test_dji_link(void)
{
    dji_state_t state;
    dji_parser_t parser;
    dji_time_sync_t sync;
    uint8_t payload[16];
    uint8_t frame[32];
    size_t length;
    size_t i;
    int rc = 0;

    CHECK(dji_crc8((const uint8_t *)"123456789", 9) == 0xF4);

    dji_state_init(&state);
    dji_parser_init(&parser);
    CHECK(!state.valid);

    pack_i16(&payload[0], 1234);
    pack_i16(&payload[2], -567);
    pack_i16(&payload[4], 9000);
    length = dji_encode_message(DJI_MSG_ATTITUDE, payload, 6, frame, sizeof(frame));
    CHECK(length == 11);
    for (i = 0; i < length; ++i) {
        rc = dji_parser_feed(&parser, frame[i], &state);
    }
    CHECK(rc == 1);
    CHECK(state.valid);
    CHECK_NEAR(state.roll_deg, 12.34f, 1e-3f);
    CHECK_NEAR(state.pitch_deg, -5.67f, 1e-3f);
    CHECK_NEAR(state.yaw_deg, 90.0f, 1e-3f);

    /* Altitude and velocity messages. */
    {
        float altitude = 42.5f;
        memcpy(payload, &altitude, 4);
        length = dji_encode_message(DJI_MSG_ALTITUDE, payload, 4, frame, sizeof(frame));
        CHECK(length == 9);
        for (i = 0; i < length; ++i) {
            dji_parser_feed(&parser, frame[i], &state);
        }
        CHECK_NEAR(state.altitude_m, 42.5f, 1e-5f);

        memcpy(&payload[0], &(float){1.0f}, 4);
        memcpy(&payload[4], &(float){-2.0f}, 4);
        memcpy(&payload[8], &(float){0.5f}, 4);
        length = dji_encode_message(DJI_MSG_VELOCITY, payload, 12, frame, sizeof(frame));
        for (i = 0; i < length; ++i) {
            dji_parser_feed(&parser, frame[i], &state);
        }
        CHECK_NEAR(state.velocity_ned_mps[0], 1.0f, 1e-5f);
        CHECK_NEAR(state.velocity_ned_mps[1], -2.0f, 1e-5f);
    }

    /* Bad CRC is rejected. */
    length = dji_encode_message(DJI_MSG_FLIGHT_STATUS, (const uint8_t *)"\x03", 1,
                                frame, sizeof(frame));
    frame[length - 1] ^= 0xFF;
    for (i = 0; i < length; ++i) {
        rc = dji_parser_feed(&parser, frame[i], &state);
    }
    CHECK(rc == -1);
    CHECK(parser.errors >= 1);

    /* Time sync accepts only the lowest-RTT estimate. */
    dji_time_sync_init(&sync);
    dji_time_sync_update(&sync, 1000000, 5000000, 4000);
    CHECK(sync.valid);
    CHECK(sync.offset_us == 4000000);
    dji_time_sync_update(&sync, 2000000, 9000000, 12000);
    CHECK(sync.offset_us == 4000000);
    dji_time_sync_update(&sync, 3000000, 6500000, 1000);
    CHECK(sync.offset_us == 3500000);

    CHECK(dji_build_command(3, 1.5f, payload, sizeof(payload)) == 5);
    CHECK(payload[0] == 3);
    CHECK(dji_encode_message(DJI_MSG_COMMAND, payload, 5, frame, sizeof(frame)) == 10);
}
