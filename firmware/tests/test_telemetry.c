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
