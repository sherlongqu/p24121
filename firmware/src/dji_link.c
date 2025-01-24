#include "dji_link.h"

#include <math.h>
#include <string.h>

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void put_f32(uint8_t *p, float v)
{
    uint32_t bits;
    memcpy(&bits, &v, sizeof(bits));
    p[0] = (uint8_t)(bits & 0xFFu);
    p[1] = (uint8_t)((bits >> 8) & 0xFFu);
    p[2] = (uint8_t)((bits >> 16) & 0xFFu);
    p[3] = (uint8_t)((bits >> 24) & 0xFFu);
}

static float get_f32(const uint8_t *p)
{
    uint32_t bits = (uint32_t)p[0]
                    | ((uint32_t)p[1] << 8)
                    | ((uint32_t)p[2] << 16)
                    | ((uint32_t)p[3] << 24);
    float v;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

static int16_t get_i16(const uint8_t *p)
{
    return (int16_t)get_u16(p);
}

uint8_t dji_crc8(const uint8_t *data, size_t length)
{
    uint8_t crc = 0;
    size_t i;
    int bit;

    if (data == NULL) {
        return 0;
    }
    for (i = 0; i < length; ++i) {
        crc ^= data[i];
        for (bit = 0; bit < 8; ++bit) {
            if ((crc & 0x80u) != 0u) {
                crc = (uint8_t)((crc << 1) ^ 0x07u);
            } else {
                crc = (uint8_t)(crc << 1);
            }
        }
    }
    return crc;
}

void dji_state_init(dji_state_t *state)
{
    if (state == NULL) {
        return;
    }
    memset(state, 0, sizeof(*state));
}

void dji_parser_init(dji_parser_t *parser)
{
    if (parser == NULL) {
        return;
    }
    memset(parser, 0, sizeof(*parser));
}

size_t dji_encode_message(uint8_t message_id,
                          const uint8_t *payload,
                          uint8_t payload_length,
                          uint8_t *output,
                          size_t capacity)
{
    size_t length;

    if (output == NULL || (payload == NULL && payload_length > 0)
        || payload_length > DJI_MAX_PAYLOAD) {
        return 0;
    }
    length = (size_t)payload_length + 5u;
    if (capacity < length) {
        return 0;
    }

    output[0] = 0x55;
    output[1] = 0xAA;
    output[2] = message_id;
    output[3] = payload_length;
    if (payload_length > 0) {
        memcpy(&output[4], payload, payload_length);
    }
    output[4 + payload_length] = dji_crc8(&output[2], (size_t)payload_length + 2u);
    return length;
}

static void apply_message(dji_state_t *state,
                          uint8_t message_id,
                          const uint8_t *payload,
                          uint8_t length)
{
    switch (message_id) {
    case DJI_MSG_ATTITUDE:
        if (length == 6) {
            state->roll_deg = get_i16(&payload[0]) * 0.01f;
            state->pitch_deg = get_i16(&payload[2]) * 0.01f;
            state->yaw_deg = get_i16(&payload[4]) * 0.01f;
            state->valid = true;
        }
        break;
    case DJI_MSG_ALTITUDE:
        if (length == 4) {
            state->altitude_m = get_f32(payload);
            state->valid = true;
        }
        break;
    case DJI_MSG_VELOCITY:
        if (length == 12) {
            state->velocity_ned_mps[0] = get_f32(&payload[0]);
            state->velocity_ned_mps[1] = get_f32(&payload[4]);
            state->velocity_ned_mps[2] = get_f32(&payload[8]);
            state->valid = true;
        }
        break;
    case DJI_MSG_FLIGHT_STATUS:
        if (length == 1) {
            state->flight_status = payload[0];
            state->valid = true;
        }
        break;
    case DJI_MSG_TIMESTAMP:
        if (length == 8) {
            state->timestamp_us = (uint64_t)get_u16(&payload[0])
                                  | ((uint64_t)get_u16(&payload[2]) << 16)
                                  | ((uint64_t)get_u16(&payload[4]) << 32)
                                  | ((uint64_t)get_u16(&payload[6]) << 48);
            state->valid = true;
        }
        break;
    case DJI_MSG_GIMBAL:
        if (length == 4) {
            state->gimbal_pitch_deg = get_i16(&payload[0]) * 0.01f;
            state->gimbal_roll_deg = get_i16(&payload[2]) * 0.01f;
            state->valid = true;
        }
        break;
    default:
        break;
    }
}

int dji_parser_feed(dji_parser_t *parser, uint8_t byte, dji_state_t *state)
{
    uint8_t payload_length;
    uint8_t expected_crc;
    uint8_t received_crc;

    if (parser == NULL || state == NULL) {
        return -1;
    }

    if (parser->length == 0 && byte != 0x55) {
        return 0;
    }
    if (parser->length == 1 && byte != 0xAA) {
        parser->length = 0;
        parser->errors++;
        return -1;
    }
    if (parser->length >= sizeof(parser->buffer)) {
        parser->length = 0;
        parser->errors++;
        return -1;
    }

    parser->buffer[parser->length++] = byte;
    if (parser->length < 4) {
        return 0;
    }

    payload_length = parser->buffer[3];
    if (payload_length > DJI_MAX_PAYLOAD) {
        parser->length = 0;
        parser->errors++;
        return -1;
    }
    if (parser->length < (uint8_t)(payload_length + 5u)) {
        return 0;
    }

    expected_crc = dji_crc8(&parser->buffer[2], (size_t)payload_length + 2u);
    received_crc = parser->buffer[4 + payload_length];
    if (expected_crc != received_crc) {
        parser->length = 0;
        parser->errors++;
        return -1;
    }

    apply_message(state, parser->buffer[2], &parser->buffer[4], payload_length);
    parser->length = 0;
    parser->frames++;
    return 1;
}

void dji_time_sync_init(dji_time_sync_t *sync)
{
    if (sync == NULL) {
        return;
    }
    sync->offset_us = 0;
    sync->best_rtt_us = UINT32_MAX;
    sync->valid = false;
}

void dji_time_sync_update(dji_time_sync_t *sync,
                          uint64_t local_us,
                          uint64_t dji_us,
                          uint32_t round_trip_us)
{
    int64_t offset;

    if (sync == NULL) {
        return;
    }
    if (sync->valid && round_trip_us > sync->best_rtt_us) {
        return;
    }
    offset = (int64_t)dji_us - (int64_t)local_us;
    sync->offset_us = offset;
    sync->best_rtt_us = round_trip_us;
    sync->valid = true;
}

size_t dji_build_command(uint8_t command_id,
                         float argument,
                         uint8_t *payload,
                         size_t capacity)
{
    if (payload == NULL || capacity < 5) {
        return 0;
    }
    payload[0] = command_id;
    put_f32(&payload[1], argument);
    return 5;
}
