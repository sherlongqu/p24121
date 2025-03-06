#include "test_util.h"

#include "depth_service.h"
#include "depth/depth_model.h"

#include <math.h>

static float water_pressure(float depth_m, float air_mbar, float temp_c)
{
    depth_medium_t medium;
    medium.salinity_ppt = 0.0f;
    medium.water_temp_c = temp_c;
    medium.gravity_mps2 = DEPTH_GRAVITY_MPS2;
    return air_mbar + depth_pressure_from_depth(depth_m, &medium) * 0.01f;
}

void test_depth_service(void)
{
    depth_service_t service;
    depth_pipeline_config_t config;
    nmea_fix_t fix;
    uint64_t timestamp = 1735689600000000ULL;
    const float air = 1013.25f;
    int i;

    depth_pipeline_config_default(&config);
    depth_service_init(&service, &config, 50000);

    for (i = 0; i < 400; ++i) {
        CHECK(depth_service_push(&service, water_pressure(5.0f, air, 18.0f),
                                 air, 18.0f, timestamp, NULL) == 0);
        timestamp += 50000;
    }

    CHECK(service.valid);
    CHECK(service.sample_count == 400);
    CHECK_NEAR(service.latest.depth_m, 5.0f, 0.01f);
    CHECK(service.latest.flags & 0x0001u);
    CHECK(service.latest.flags & 0x0002u);
    CHECK(service.latest.timestamp_us == timestamp - 50000);
    CHECK(service.latest.quality > 0.5f);

    fix.valid = true;
    fix.fix_quality = 4;
    fix.latitude_deg = 31.230416;
    fix.longitude_deg = 121.473701;
    fix.altitude_msl_m = 4.5f;
    fix.hdop = 0.6f;
    fix.satellites = 28;
    depth_service_set_gnss(&service, &fix);
    CHECK(service.gnss.valid);
    CHECK_NEAR(service.gnss.latitude_deg, 31.230416, 1e-9);

    CHECK(depth_service_push(&service, NAN, air, 18.0f, timestamp, NULL) == -1);
    timestamp += 50000;
    CHECK(depth_service_push(&service, water_pressure(5.0f, air, 18.0f),
                             air, 18.0f, timestamp, &fix) == 0);
    CHECK(service.gnss.fix_quality == 4);
}
