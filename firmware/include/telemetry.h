#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TEL_VERSION 0x01
#define TEL_MAGIC_0 0xA5
#define TEL_MAGIC_1 0x5A
#define TEL_HEADER_SIZE 9
#define TEL_CRC_SIZE 2
#define TEL_MAX_PAYLOAD 512
#define TEL_MAX_FRAME (TEL_HEADER_SIZE + TEL_MAX_PAYLOAD + TEL_CRC_SIZE)
#define TEL_MAX_ENCODED (TEL_MAX_FRAME + (TEL_MAX_FRAME / 254) + 1)
#define TEL_STREAM_BUFFER 600

typedef enum {
    TEL_TYPE_HELLO = 0x01,
    TEL_TYPE_HEARTBEAT = 0x02,
    TEL_TYPE_DEPTH = 0x03,
    TEL_TYPE_GNSS = 0x04,
    TEL_TYPE_STATUS = 0x05,
    TEL_TYPE_EVENT = 0x06,
    TEL_TYPE_COMMAND = 0x10,
    TEL_TYPE_ACK = 0x11,
    TEL_TYPE_CONFIG = 0x12,
    TEL_TYPE_CONFIG_ACK = 0x13,
    TEL_TYPE_LOG = 0x20,
    TEL_TYPE_RTCM = 0x21
} tel_type_t;

#define TEL_FLAG_ACK_REQUIRED 0x01u
#define TEL_FLAG_RETRANSMIT 0x02u
#define TEL_FLAG_PRIORITY 0x04u
#define TEL_FLAG_SIMULATED 0x08u

typedef enum {
    TEL_CMD_START_MISSION = 1,
    TEL_CMD_STOP_MISSION = 2,
    TEL_CMD_DEPLOY = 3,
    TEL_CMD_RETRACT = 4,
    TEL_CMD_ZERO_CALIBRATE = 5,
    TEL_CMD_SET_SALINITY = 6,
    TEL_CMD_REQUEST_STATUS = 7,
    TEL_CMD_ABORT = 8,
    TEL_CMD_CLEAR_FAULT = 9,
    TEL_CMD_SET_TARGET_LINE = 10,
    TEL_CMD_SET_MEASURE_TIME = 11,
    TEL_CMD_SET_SETTLE_TIME = 12
} tel_command_id_t;

typedef enum {
    TEL_ACK_OK = 0,
    TEL_ACK_UNKNOWN_COMMAND = 1,
    TEL_ACK_INVALID_ARGUMENT = 2,
    TEL_ACK_BUSY = 3,
    TEL_ACK_HARDWARE_FAULT = 4
} tel_ack_result_t;

typedef enum {
    TEL_EVENT_MISSION_STARTED = 1,
    TEL_EVENT_DEPLOY_STARTED = 2,
    TEL_EVENT_BOTTOM_REACHED = 3,
    TEL_EVENT_DEPTH_STABLE = 4,
    TEL_EVENT_MEASURE_COMPLETE = 5,
    TEL_EVENT_RETRACT_STARTED = 6,
    TEL_EVENT_MISSION_COMPLETE = 7,
    TEL_EVENT_MISSION_ABORTED = 8,
    TEL_EVENT_WINCH_STALL = 9,
    TEL_EVENT_TIMEOUT = 10,
    TEL_EVENT_LOW_BATTERY = 11,
    TEL_EVENT_SENSOR_FAULT = 12,
    TEL_EVENT_ZERO_CALIBRATED = 13,
    TEL_EVENT_LINK_RESTORED = 14
} tel_event_code_t;

#define TEL_ERROR_WATER_SENSOR 0x00000001u
#define TEL_ERROR_AIR_SENSOR 0x00000002u
#define TEL_ERROR_WINCH_STALL 0x00000004u
#define TEL_ERROR_WINCH_ENCODER 0x00000008u
#define TEL_ERROR_RTK 0x00000010u
#define TEL_ERROR_RADIO 0x00000020u
#define TEL_ERROR_LOW_BATTERY 0x00000040u
#define TEL_ERROR_WATCHDOG 0x00000080u
#define TEL_ERROR_CALIBRATION 0x00000100u

typedef struct {
    uint8_t type;
    uint8_t flags;
    uint16_t seq;
    uint16_t payload_len;
    uint8_t payload[TEL_MAX_PAYLOAD];
} tel_frame_t;

typedef struct {
    uint8_t buffer[TEL_STREAM_BUFFER];
    uint16_t length;
    uint32_t frames;
    uint32_t errors;
} tel_stream_t;

typedef struct {
    uint16_t version;
    uint16_t build;
    uint32_t device_id;
    uint32_t capabilities;
} tel_hello_t;

typedef struct {
    uint32_t uptime_ms;
    uint8_t mission_state;
    uint16_t battery_mv;
    int8_t rssi_dbm;
} tel_heartbeat_t;

typedef struct {
    uint64_t timestamp_us;
    float depth_m;
    float raw_depth_m;
    float pressure_mbar;
    float air_pressure_mbar;
    float water_temp_c;
    float quality;
    uint16_t flags;
} tel_depth_t;

typedef struct {
    uint64_t timestamp_us;
    double latitude_deg;
    double longitude_deg;
    float altitude_msl_m;
    float horizontal_accuracy_m;
    float vertical_accuracy_m;
    uint8_t fix_type;
    uint8_t satellites;
} tel_gnss_t;

typedef struct {
    uint32_t uptime_ms;
    uint8_t mission_state;
    uint16_t battery_mv;
    int8_t rssi_dbm;
    int8_t cpu_temp_c;
    uint32_t samples;
    uint32_t rejected;
    float winch_line_m;
    uint32_t error_flags;
} tel_status_t;

typedef struct {
    uint64_t timestamp_us;
    uint16_t code;
    uint8_t severity;
    float argument;
} tel_event_t;

typedef struct {
    uint8_t command_id;
    float arg0;
    float arg1;
} tel_command_t;

typedef struct {
    uint16_t acked_seq;
    uint8_t result;
} tel_ack_t;

typedef struct {
    uint8_t key;
    float value;
} tel_config_t;

typedef struct {
    uint8_t key;
    uint8_t result;
    float value;
} tel_config_ack_t;

uint16_t tel_crc16(const uint8_t *data, size_t length);

size_t tel_cobs_encode(const uint8_t *input,
                       size_t length,
                       uint8_t *output,
                       size_t capacity);
int tel_cobs_decode(const uint8_t *input,
                    size_t length,
                    uint8_t *output,
                    size_t capacity);

/* Returns encoded size including the trailing 0x00 delimiter, or 0. */
size_t tel_frame_encode(const tel_frame_t *frame, uint8_t *output, size_t capacity);

/* Input is COBS-encoded bytes without the delimiter. Returns 0 on success. */
int tel_frame_decode(const uint8_t *input, size_t length, tel_frame_t *frame);

void tel_stream_init(tel_stream_t *stream);

/*
 * Feed one received byte.
 * Returns 1 when a frame is available, 0 when more bytes are needed, -1 when the
 * byte completed an invalid frame (the decoder is already resynchronised).
 */
int tel_stream_feed(tel_stream_t *stream, uint8_t byte, tel_frame_t *frame);

size_t tel_pack_hello(const tel_hello_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_heartbeat(const tel_heartbeat_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_depth(const tel_depth_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_gnss(const tel_gnss_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_status(const tel_status_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_event(const tel_event_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_command(const tel_command_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_ack(const tel_ack_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_config(const tel_config_t *msg, uint8_t *buffer, size_t capacity);
size_t tel_pack_config_ack(const tel_config_ack_t *msg, uint8_t *buffer, size_t capacity);

int tel_unpack_hello(const uint8_t *buffer, size_t length, tel_hello_t *msg);
int tel_unpack_heartbeat(const uint8_t *buffer, size_t length, tel_heartbeat_t *msg);
int tel_unpack_depth(const uint8_t *buffer, size_t length, tel_depth_t *msg);
int tel_unpack_gnss(const uint8_t *buffer, size_t length, tel_gnss_t *msg);
int tel_unpack_status(const uint8_t *buffer, size_t length, tel_status_t *msg);
int tel_unpack_event(const uint8_t *buffer, size_t length, tel_event_t *msg);
int tel_unpack_command(const uint8_t *buffer, size_t length, tel_command_t *msg);
int tel_unpack_ack(const uint8_t *buffer, size_t length, tel_ack_t *msg);
int tel_unpack_config(const uint8_t *buffer, size_t length, tel_config_t *msg);
int tel_unpack_config_ack(const uint8_t *buffer, size_t length, tel_config_ack_t *msg);

#ifdef __cplusplus
}
#endif

#endif /* TELEMETRY_H */
