#ifndef DEPTH_SERVICE_H
#define DEPTH_SERVICE_H

#include <stdbool.h>
#include <stdint.h>

#include "depth/depth_pipeline.h"
#include "nmea.h"
#include "telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    depth_pipeline_t pipeline;
    tel_depth_t latest;
    nmea_fix_t gnss;
    uint64_t last_sample_us;
    uint32_t sample_interval_us;
    uint32_t sample_count;
    bool valid;
} depth_service_t;

void depth_service_init(depth_service_t *service,
                        const depth_pipeline_config_t *config,
                        uint32_t sample_interval_us);

/*
 * Process one pair of pressure readings. timestamp_us is the UTC epoch time.
 * Returns 0 on success, -1 on invalid input.
 */
int depth_service_push(depth_service_t *service,
                       float water_mbar,
                       float air_mbar,
                       float temperature_c,
                       uint64_t timestamp_us,
                       const nmea_fix_t *fix);

void depth_service_set_gnss(depth_service_t *service, const nmea_fix_t *fix);

#ifdef __cplusplus
}
#endif

#endif /* DEPTH_SERVICE_H */
