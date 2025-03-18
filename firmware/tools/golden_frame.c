#include "telemetry.h"

#include <stdio.h>
#include <string.h>

int main(void)
{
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
    if (n == 0) {
        fprintf(stderr, "encode failed\n");
        return 1;
    }

    printf("static const uint8_t golden[%zu] = {", n);
    for (i = 0; i < n; ++i) {
        if ((i % 12u) == 0u) {
            printf("\n    ");
        }
        printf("0x%02X, ", encoded[i]);
    }
    printf("\n};\n");
    return 0;
}
