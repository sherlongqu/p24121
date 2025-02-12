#include "telemetry.h"

#include <math.h>
#include <string.h>

#define DEPTH_PAYLOAD_SIZE 34
#define GNSS_PAYLOAD_SIZE 40
#define STATUS_PAYLOAD_SIZE 28
#define EVENT_PAYLOAD_SIZE 16

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_u64(uint8_t *p, uint64_t v)
{
    put_u32(p, (uint32_t)(v & 0xFFFFFFFFu));
    put_u32(p + 4, (uint32_t)(v >> 32));
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0]
           | ((uint32_t)p[1] << 8)
           | ((uint32_t)p[2] << 16)
           | ((uint32_t)p[3] << 24);
}

static uint64_t get_u64(const uint8_t *p)
{
    return (uint64_t)get_u32(p) | ((uint64_t)get_u32(p + 4) << 32);
}

static void put_f32(uint8_t *p, float v)
{
    uint32_t bits;
    memcpy(&bits, &v, sizeof(bits));
    put_u32(p, bits);
}

static float get_f32(const uint8_t *p)
{
    uint32_t bits = get_u32(p);
    float v;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

static void put_f64(uint8_t *p, double v)
{
    uint64_t bits;
    memcpy(&bits, &v, sizeof(bits));
    put_u64(p, bits);
}

static double get_f64(const uint8_t *p)
{
    uint64_t bits = get_u64(p);
    double v;
    memcpy(&v, &bits, sizeof(v));
    return v;
}

uint16_t tel_crc16(const uint8_t *data, size_t length)
{
    uint16_t crc = 0xFFFFu;
    size_t i;
    int bit;

    if (data == NULL) {
        return length == 0 ? 0xFFFFu : 0u;
    }

    for (i = 0; i < length; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (bit = 0; bit < 8; ++bit) {
            if ((crc & 0x8000u) != 0u) {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

size_t tel_cobs_encode(const uint8_t *input,
                       size_t length,
                       uint8_t *output,
                       size_t capacity)
{
    size_t read_index = 0;
    size_t write_index = 1;
    size_t code_index = 0;
    uint8_t code = 1;

    if (output == NULL || (input == NULL && length > 0) || capacity < 2) {
        return 0;
    }

    while (read_index < length) {
        if (input[read_index] == 0) {
            if (code_index >= capacity) {
                return 0;
            }
            output[code_index] = code;
            code = 1;
            code_index = write_index++;
            if (write_index > capacity) {
                return 0;
            }
            read_index++;
        } else {
            if (write_index >= capacity) {
                return 0;
            }
            output[write_index++] = input[read_index++];
            code++;
            if (code == 0xFFu) {
                if (code_index >= capacity) {
                    return 0;
                }
                output[code_index] = code;
                code = 1;
                code_index = write_index++;
                if (write_index > capacity) {
                    return 0;
                }
            }
        }
    }

    if (code_index >= capacity) {
        return 0;
    }
    output[code_index] = code;
    return write_index;
}

int tel_cobs_decode(const uint8_t *input,
                    size_t length,
                    uint8_t *output,
                    size_t capacity)
{
    size_t read_index = 0;
    size_t write_index = 0;
    uint8_t code;
    uint8_t i;

    if ((input == NULL && length > 0) || output == NULL) {
        return -1;
    }

    while (read_index < length) {
        code = input[read_index++];
        if (code == 0) {
            return -1;
        }
        for (i = 1; i < code; ++i) {
            if (read_index >= length || write_index >= capacity) {
                return -1;
            }
            output[write_index++] = input[read_index++];
        }
        if (code < 0xFFu && read_index < length) {
            if (write_index >= capacity) {
                return -1;
            }
            output[write_index++] = 0;
        }
    }

    return (int)write_index;
}

size_t tel_frame_encode(const tel_frame_t *frame, uint8_t *output, size_t capacity)
{
    uint8_t raw[TEL_MAX_FRAME];
    size_t raw_length;
    size_t encoded;
    uint16_t crc;

    if (frame == NULL || output == NULL || frame->payload_len > TEL_MAX_PAYLOAD) {
        return 0;
    }

    raw[0] = TEL_MAGIC_0;
    raw[1] = TEL_MAGIC_1;
    raw[2] = TEL_VERSION;
    raw[3] = frame->type;
    raw[4] = frame->flags;
    put_u16(&raw[5], frame->seq);
    put_u16(&raw[7], frame->payload_len);
    if (frame->payload_len > 0) {
        memcpy(&raw[TEL_HEADER_SIZE], frame->payload, frame->payload_len);
    }

    raw_length = TEL_HEADER_SIZE + frame->payload_len;
    crc = tel_crc16(raw, raw_length);
    put_u16(&raw[raw_length], crc);
    raw_length += TEL_CRC_SIZE;

    if (capacity < 2) {
        return 0;
    }
    encoded = tel_cobs_encode(raw, raw_length, output, capacity - 1);
    if (encoded == 0) {
        return 0;
    }
    output[encoded] = 0x00;
    return encoded + 1;
}

int tel_frame_decode(const uint8_t *input, size_t length, tel_frame_t *frame)
{
    uint8_t raw[TEL_MAX_FRAME];
    int raw_length;
    uint16_t payload_length;
    uint16_t expected_crc;
    uint16_t received_crc;

    if (input == NULL || frame == NULL || length == 0) {
        return -1;
    }

    raw_length = tel_cobs_decode(input, length, raw, sizeof(raw));
    if (raw_length < 0) {
        return -1;
    }
    if ((size_t)raw_length < TEL_HEADER_SIZE + TEL_CRC_SIZE) {
        return -1;
    }
    if (raw[0] != TEL_MAGIC_0 || raw[1] != TEL_MAGIC_1 || raw[2] != TEL_VERSION) {
        return -1;
    }

    payload_length = get_u16(&raw[7]);
    if (payload_length > TEL_MAX_PAYLOAD) {
        return -1;
    }
    if ((size_t)raw_length != (size_t)TEL_HEADER_SIZE + (size_t)payload_length + (size_t)TEL_CRC_SIZE) {
        return -1;
    }

    received_crc = get_u16(&raw[TEL_HEADER_SIZE + payload_length]);
    expected_crc = tel_crc16(raw, TEL_HEADER_SIZE + payload_length);
    if (received_crc != expected_crc) {
        return -1;
    }

    frame->type = raw[3];
    frame->flags = raw[4];
    frame->seq = get_u16(&raw[5]);
    frame->payload_len = payload_length;
    if (payload_length > 0) {
        memcpy(frame->payload, &raw[TEL_HEADER_SIZE], payload_length);
    }
    return 0;
}

void tel_stream_init(tel_stream_t *stream)
{
    if (stream == NULL) {
        return;
    }
    memset(stream, 0, sizeof(*stream));
}

int tel_stream_feed(tel_stream_t *stream, uint8_t byte, tel_frame_t *frame)
{
    if (stream == NULL) {
        return -1;
    }

    if (byte == 0x00u) {
        if (stream->length == 0) {
            return 0;
        }
        if (tel_frame_decode(stream->buffer, stream->length, frame) == 0) {
            stream->length = 0;
            stream->frames++;
            return 1;
        }
        stream->length = 0;
        stream->errors++;
        return -1;
    }

    if (stream->length >= sizeof(stream->buffer)) {
        stream->length = 0;
        stream->errors++;
        return -1;
    }
    stream->buffer[stream->length++] = byte;
    return 0;
}

size_t tel_pack_hello(const tel_hello_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < 12) {
        return 0;
    }
    put_u16(&buffer[0], msg->version);
    put_u16(&buffer[2], msg->build);
    put_u32(&buffer[4], msg->device_id);
    put_u32(&buffer[8], msg->capabilities);
    return 12;
}

size_t tel_pack_heartbeat(const tel_heartbeat_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < 9) {
        return 0;
    }
    put_u32(&buffer[0], msg->uptime_ms);
    buffer[4] = msg->mission_state;
    put_u16(&buffer[5], msg->battery_mv);
    buffer[7] = (uint8_t)msg->rssi_dbm;
    buffer[8] = 0;
    return 9;
}

size_t tel_pack_depth(const tel_depth_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < DEPTH_PAYLOAD_SIZE) {
        return 0;
    }
    put_u64(&buffer[0], msg->timestamp_us);
    put_f32(&buffer[8], msg->depth_m);
    put_f32(&buffer[12], msg->raw_depth_m);
    put_f32(&buffer[16], msg->pressure_mbar);
    put_f32(&buffer[20], msg->air_pressure_mbar);
    put_f32(&buffer[24], msg->water_temp_c);
    put_f32(&buffer[28], msg->quality);
    put_u16(&buffer[32], msg->flags);
    return DEPTH_PAYLOAD_SIZE;
}

size_t tel_pack_gnss(const tel_gnss_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < GNSS_PAYLOAD_SIZE) {
        return 0;
    }
    put_u64(&buffer[0], msg->timestamp_us);
    put_f64(&buffer[8], msg->latitude_deg);
    put_f64(&buffer[16], msg->longitude_deg);
    put_f32(&buffer[24], msg->altitude_msl_m);
    put_f32(&buffer[28], msg->horizontal_accuracy_m);
    put_f32(&buffer[32], msg->vertical_accuracy_m);
    buffer[36] = msg->fix_type;
    buffer[37] = msg->satellites;
    put_u16(&buffer[38], 0);
    return GNSS_PAYLOAD_SIZE;
}

size_t tel_pack_status(const tel_status_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < STATUS_PAYLOAD_SIZE) {
        return 0;
    }
    put_u32(&buffer[0], msg->uptime_ms);
    buffer[4] = msg->mission_state;
    put_u16(&buffer[5], msg->battery_mv);
    buffer[7] = (uint8_t)msg->rssi_dbm;
    buffer[8] = (uint8_t)msg->cpu_temp_c;
    put_u32(&buffer[9], msg->samples);
    put_u32(&buffer[13], msg->rejected);
    put_f32(&buffer[17], msg->winch_line_m);
    put_u32(&buffer[21], msg->error_flags);
    buffer[25] = 0;
    buffer[26] = 0;
    buffer[27] = 0;
    return STATUS_PAYLOAD_SIZE;
}

size_t tel_pack_event(const tel_event_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < EVENT_PAYLOAD_SIZE) {
        return 0;
    }
    put_u64(&buffer[0], msg->timestamp_us);
    put_u16(&buffer[8], msg->code);
    buffer[10] = msg->severity;
    buffer[11] = 0;
    put_f32(&buffer[12], msg->argument);
    return EVENT_PAYLOAD_SIZE;
}

size_t tel_pack_command(const tel_command_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < 9) {
        return 0;
    }
    buffer[0] = msg->command_id;
    put_f32(&buffer[1], msg->arg0);
    put_f32(&buffer[5], msg->arg1);
    return 9;
}

size_t tel_pack_ack(const tel_ack_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < 4) {
        return 0;
    }
    put_u16(&buffer[0], msg->acked_seq);
    buffer[2] = msg->result;
    buffer[3] = 0;
    return 4;
}

size_t tel_pack_config(const tel_config_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < 6) {
        return 0;
    }
    buffer[0] = msg->key;
    buffer[1] = 0;
    put_f32(&buffer[2], msg->value);
    return 6;
}

size_t tel_pack_config_ack(const tel_config_ack_t *msg, uint8_t *buffer, size_t capacity)
{
    if (msg == NULL || buffer == NULL || capacity < 8) {
        return 0;
    }
    buffer[0] = msg->key;
    buffer[1] = msg->result;
    put_u16(&buffer[2], 0);
    put_f32(&buffer[4], msg->value);
    return 8;
}

int tel_unpack_hello(const uint8_t *buffer, size_t length, tel_hello_t *msg)
{
    if (buffer == NULL || msg == NULL || length != 12) {
        return -1;
    }
    msg->version = get_u16(&buffer[0]);
    msg->build = get_u16(&buffer[2]);
    msg->device_id = get_u32(&buffer[4]);
    msg->capabilities = get_u32(&buffer[8]);
    return 0;
}

int tel_unpack_heartbeat(const uint8_t *buffer, size_t length, tel_heartbeat_t *msg)
{
    if (buffer == NULL || msg == NULL || length != 9) {
        return -1;
    }
    msg->uptime_ms = get_u32(&buffer[0]);
    msg->mission_state = buffer[4];
    msg->battery_mv = get_u16(&buffer[5]);
    msg->rssi_dbm = (int8_t)buffer[7];
    return 0;
}

int tel_unpack_depth(const uint8_t *buffer, size_t length, tel_depth_t *msg)
{
    if (buffer == NULL || msg == NULL || length != DEPTH_PAYLOAD_SIZE) {
        return -1;
    }
    msg->timestamp_us = get_u64(&buffer[0]);
    msg->depth_m = get_f32(&buffer[8]);
    msg->raw_depth_m = get_f32(&buffer[12]);
    msg->pressure_mbar = get_f32(&buffer[16]);
    msg->air_pressure_mbar = get_f32(&buffer[20]);
    msg->water_temp_c = get_f32(&buffer[24]);
    msg->quality = get_f32(&buffer[28]);
    msg->flags = get_u16(&buffer[32]);
    return 0;
}

int tel_unpack_gnss(const uint8_t *buffer, size_t length, tel_gnss_t *msg)
{
    if (buffer == NULL || msg == NULL || length != GNSS_PAYLOAD_SIZE) {
        return -1;
    }
    msg->timestamp_us = get_u64(&buffer[0]);
    msg->latitude_deg = get_f64(&buffer[8]);
    msg->longitude_deg = get_f64(&buffer[16]);
    msg->altitude_msl_m = get_f32(&buffer[24]);
    msg->horizontal_accuracy_m = get_f32(&buffer[28]);
    msg->vertical_accuracy_m = get_f32(&buffer[32]);
    msg->fix_type = buffer[36];
    msg->satellites = buffer[37];
    return 0;
}

int tel_unpack_status(const uint8_t *buffer, size_t length, tel_status_t *msg)
{
    if (buffer == NULL || msg == NULL || length != STATUS_PAYLOAD_SIZE) {
        return -1;
    }
    msg->uptime_ms = get_u32(&buffer[0]);
    msg->mission_state = buffer[4];
    msg->battery_mv = get_u16(&buffer[5]);
    msg->rssi_dbm = (int8_t)buffer[7];
    msg->cpu_temp_c = (int8_t)buffer[8];
    msg->samples = get_u32(&buffer[9]);
    msg->rejected = get_u32(&buffer[13]);
    msg->winch_line_m = get_f32(&buffer[17]);
    msg->error_flags = get_u32(&buffer[21]);
    return 0;
}

int tel_unpack_event(const uint8_t *buffer, size_t length, tel_event_t *msg)
{
    if (buffer == NULL || msg == NULL || length != EVENT_PAYLOAD_SIZE) {
        return -1;
    }
    msg->timestamp_us = get_u64(&buffer[0]);
    msg->code = get_u16(&buffer[8]);
    msg->severity = buffer[10];
    msg->argument = get_f32(&buffer[12]);
    return 0;
}

int tel_unpack_command(const uint8_t *buffer, size_t length, tel_command_t *msg)
{
    if (buffer == NULL || msg == NULL || length != 9) {
        return -1;
    }
    msg->command_id = buffer[0];
    msg->arg0 = get_f32(&buffer[1]);
    msg->arg1 = get_f32(&buffer[5]);
    return 0;
}

int tel_unpack_ack(const uint8_t *buffer, size_t length, tel_ack_t *msg)
{
    if (buffer == NULL || msg == NULL || length != 4) {
        return -1;
    }
    msg->acked_seq = get_u16(&buffer[0]);
    msg->result = buffer[2];
    return 0;
}

int tel_unpack_config(const uint8_t *buffer, size_t length, tel_config_t *msg)
{
    if (buffer == NULL || msg == NULL || length != 6) {
        return -1;
    }
    msg->key = buffer[0];
    msg->value = get_f32(&buffer[2]);
    return 0;
}

int tel_unpack_config_ack(const uint8_t *buffer, size_t length, tel_config_ack_t *msg)
{
    if (buffer == NULL || msg == NULL || length != 8) {
        return -1;
    }
    msg->key = buffer[0];
    msg->result = buffer[1];
    msg->value = get_f32(&buffer[4]);
    return 0;
}
