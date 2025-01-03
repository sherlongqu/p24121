#include "test_util.h"

#include "depth/depth_pipeline.h"

#include <math.h>

static float water_pressure(float depth_m, float air_mbar, float temp_c)
{
    depth_medium_t medium;
    medium.salinity_ppt = 0.0f;
    medium.water_temp_c = temp_c;
    medium.gravity_mps2 = DEPTH_GRAVITY_MPS2;
    return air_mbar + depth_pressure_from_depth(depth_m, &medium) * 0.01f;
}

void test_depth_pipeline(void)
{
    depth_pipeline_t pipeline;
    depth_pipeline_config_t config;
    depth_output_t out;
    const float air = 1013.25f;
    const float temp = 18.0f;
    int i;

    depth_pipeline_config_default(&config);
    depth_pipeline_init(&pipeline, &config);

    for (i = 0; i < 400; ++i) {
        int rc = depth_pipeline_push(&pipeline, water_pressure(5.0f, air, temp),
                                     air, temp, 0.05f, &out);
        CHECK(rc == 0);
    }
    CHECK_NEAR(out.depth_m, 5.0f, 0.01f);
    CHECK_NEAR(out.velocity_mps, 0.0f, 0.01f);
    CHECK(out.stable);
    CHECK(out.quality > 0.5f);
    CHECK(pipeline.samples == 400);

    /* Single-sample spike. */
    depth_pipeline_push(&pipeline, water_pressure(20.0f, air, temp), air, temp,
                        0.05f, &out);
    CHECK_NEAR(out.depth_m, 5.0f, 0.03f);

    /* Recovery: the spike leaves the 32-sample noise window after 32 samples,
       then the stability timer needs another 2 s. */
    for (i = 0; i < 80; ++i) {
        depth_pipeline_push(&pipeline, water_pressure(5.0f, air, temp), air, temp,
                            0.05f, &out);
    }
    CHECK_NEAR(out.depth_m, 5.0f, 0.01f);
    CHECK(out.stable);

    /* Negative gauge pressure is preserved internally but reported as zero. */
    depth_pipeline_push(&pipeline, air - 1.0f, air, temp, 0.05f, &out);
    CHECK(out.depth_m >= 0.0f);

    CHECK(depth_pipeline_push(&pipeline, 0.0f, 0.0f, 0.0f, 0.0f, &out) == -1);
    CHECK(pipeline.max_depth_m >= 5.0f);

    depth_pipeline_reset(&pipeline);
    CHECK(pipeline.samples == 0);
    CHECK(pipeline.stable == false);
}
