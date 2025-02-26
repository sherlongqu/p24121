#include "depth_service.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

void depth_service_init(depth_service_t *service,
                        const depth_pipeline_config_t *config,
                        uint32_t sample_interval_us)
{
    if (service == NULL) {
        return;
    }
    memset(service, 0, sizeof(*service));
    depth_pipeline_init(&service->pipeline, config);
    service->sample_interval_us = sample_interval_us > 0 ? sample_interval_us : 50000u;
}

void depth_service_set_gnss(depth_service_t *service, const nmea_fix_t *fix)
{
    if (service == NULL || fix == NULL) {
        return;
    }
    service->gnss = *fix;
}

int depth_service_push(depth_service_t *service,
                       float water_mbar,
                       float air_mbar,
                       float temperature_c,
                       uint64_t timestamp_us,
                       const nmea_fix_t *fix)
{
    depth_output_t output;
    float dt_s;
    uint32_t flags = 0;

    if (service == NULL) {
        return -1;
    }
    if (!isfinite(water_mbar) || !isfinite(air_mbar)
        || !isfinite(temperature_c)) {
        return -1;
    }

    if (service->last_sample_us == 0 || timestamp_us <= service->last_sample_us) {
        dt_s = (float)service->sample_interval_us / 1000000.0f;
    } else {
        dt_s = (float)(timestamp_us - service->last_sample_us) / 1000000.0f;
    }
    if (dt_s <= 0.0f || dt_s > 2.0f) {
        dt_s = (float)service->sample_interval_us / 1000000.0f;
    }

    if (depth_pipeline_push(&service->pipeline, water_mbar, air_mbar,
                            temperature_c, dt_s, &output) != 0) {
        return -1;
    }

    if (output.stable) {
        flags |= 0x0001u;
    }
    flags |= 0x0002u; /* calibrated model is always applied */
    if (output.outlier_rejected) {
        flags |= 0x0008u;
    }

    service->latest.timestamp_us = timestamp_us;
    service->latest.depth_m = output.depth_m;
    service->latest.raw_depth_m = output.raw_depth_m;
    service->latest.pressure_mbar = output.pressure_mbar;
    service->latest.air_pressure_mbar = output.air_pressure_mbar;
    service->latest.water_temp_c = output.water_temp_c;
    service->latest.quality = output.quality;
    service->latest.flags = (uint16_t)flags;

    if (fix != NULL) {
        service->gnss = *fix;
    }

    service->last_sample_us = timestamp_us;
    service->sample_count++;
    service->valid = true;
    return 0;
}
