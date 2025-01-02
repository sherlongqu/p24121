#include "test_util.h"

#include "depth/depth_model.h"

#include <math.h>

void test_depth_model(void)
{
    depth_medium_t fresh;
    depth_medium_t sea;
    depth_calibration_t cal;
    float depth;

    fresh.salinity_ppt = 0.0f;
    fresh.water_temp_c = 20.0f;
    fresh.gravity_mps2 = DEPTH_GRAVITY_MPS2;

    CHECK_NEAR(depth_medium_density(&fresh), 998.2f, 0.3f);

    fresh.water_temp_c = 4.0f;
    CHECK_NEAR(depth_medium_density(&fresh), 1000.0f, 0.2f);

    sea.salinity_ppt = 35.0f;
    sea.water_temp_c = 20.0f;
    sea.gravity_mps2 = DEPTH_GRAVITY_MPS2;
    CHECK_NEAR(depth_medium_density(&sea), 1026.2f, 2.0f);
    CHECK(depth_medium_density(&sea) > depth_medium_density(&fresh));

    fresh.water_temp_c = 20.0f;
    depth = depth_from_pressure(98066.5f, &fresh);
    CHECK_NEAR(depth, 10.0f, 0.02f);

    CHECK_NEAR(depth_pressure_from_depth(depth, &fresh), 98066.5f, 20.0f);
    CHECK_NEAR(depth_from_pressure(-500.0f, &fresh), -0.051f, 0.002f);

    depth_calibration_default(&cal, 20.0f);
    CHECK_NEAR(cal.c1, 0.1021f, 0.001f);
    CHECK_NEAR(depth_calibration_apply(&cal, 98.0665f, 20.0f), 10.0f, 0.02f);
    CHECK_NEAR(depth_calibration_apply(&cal, 0.0f, 20.0f), 0.0f, 1e-4f);

    CHECK_NEAR(depth_tether_vertical(10.0f, 0.0f), 10.0f, 1e-5f);
    CHECK_NEAR(depth_tether_vertical(10.0f, 60.0f), 5.0f, 1e-4f);
    CHECK_NEAR(depth_bottom_elevation(102.5f, 12.25f), 90.25f, 1e-4f);
}
