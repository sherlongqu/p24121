#ifndef DJI_LINK_H
#define DJI_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DJI_MAX_PAYLOAD 64
#define DJI_MAX_FRAME (4 + DJI_MAX_PAYLOAD + 1)
#define DJI_PARSER_BUFFER 128

typedef enum {
    DJI_MSG_ATTITUDE = 1,
    DJI_MSG_ALTITUDE = 2,
    DJI_MSG_VELOCITY = 3,
    DJI_MSG_FLIGHT_STATUS = 4,
    DJI_MSG_TIMESTAMP = 5,
    DJI_MSG_GIMBAL = 6,
    DJI_MSG_COMMAND = 7
} dji_message_id_t;

typedef struct {
    float roll_deg;
    float pitch_deg;
    float yaw_deg;
    float altitude_m;
    float velocity_ned_mps[3];
    uint8_t flight_status;
    uint64_t timestamp_us;
    float gimbal_pitch_deg;
    float gimbal_roll_deg;
    bool valid;
} dji_state_t;

typedef struct {
    uint8_t buffer[DJI_PARSER_BUFFER];
    uint8_t length;
    uint32_t frames;
    uint32_t errors;
} dji_parser_t;

typedef struct {
    int64_t offset_us;
    uint32_t best_rtt_us;
    bool valid;
} dji_time_sync_t;

void dji_state_init(dji_state_t *state);
void dji_parser_init(dji_parser_t *parser);

/*
 * Feed one byte. Returns 1 when a message was applied, 0 when more bytes are
 * needed, -1 when a frame was discarded.
 */
int dji_parser_feed(dji_parser_t *parser, uint8_t byte, dji_state_t *state);

/* Returns encoded length, or 0 on invalid input. */
size_t dji_encode_message(uint8_t message_id,
                          const uint8_t *payload,
                          uint8_t payload_length,
                          uint8_t *output,
                          size_t capacity);

uint8_t dji_crc8(const uint8_t *data, size_t length);

void dji_time_sync_init(dji_time_sync_t *sync);
void dji_time_sync_update(dji_time_sync_t *sync,
                          uint64_t local_us,
                          uint64_t dji_us,
                          uint32_t round_trip_us);

/* Build a command payload: u8 command + f32 argument. */
size_t dji_build_command(uint8_t command_id,
                         float argument,
                         uint8_t *payload,
                         size_t capacity);

#ifdef __cplusplus
}
#endif

#endif /* DJI_LINK_H */
