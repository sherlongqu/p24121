#include "depth/depth_pipeline.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static float clampf(float v, float lo, float hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

void depth_pipeline_config_default(depth_pipeline_config_t *config)
{
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(*config));
    config->medium.salinity_ppt = 0.0f;
    config->medium.water_temp_c = DEPTH_REF_TEMP_C;
    config->medium.gravity_mps2 = DEPTH_GRAVITY_MPS2;
    depth_calibration_default(&config->calibration, DEPTH_REF_TEMP_C);

    config->median_window = 5;
    config->kalman_accel_q = 0.02f;
    config->kalman_meas_r = 0.0004f;
    config->gate_sigma = 4.0f;
    config->stable_velocity_mps = 0.05f;
    config->stable_stddev_m = 0.015f;
    config->stable_hold_ms = 2000;
}

void depth_pipeline_init(depth_pipeline_t *pipeline,
                         const depth_pipeline_config_t *config)
{
    depth_pipeline_config_t defaults;

    if (pipeline == NULL) {
        return;
    }

    if (config == NULL) {
        depth_pipeline_config_default(&defaults);
        config = &defaults;
    }

    memset(pipeline, 0, sizeof(*pipeline));
    pipeline->config = *config;

    median_filter_init(&pipeline->median, config->median_window);
    depth_kalman_init(&pipeline->kalman, 0.0f, config->kalman_meas_r);
    pipeline->kalman.accel_q = config->kalman_accel_q;
    pipeline->kalman.gate_sigma = config->gate_sigma;

    depth_ring_init(&pipeline->history);
    pipeline->min_depth_m = 0.0f;
    pipeline->max_depth_m = 0.0f;
}

void depth_pipeline_reset(depth_pipeline_t *pipeline)
{
    depth_pipeline_config_t config;

    if (pipeline == NULL) {
        return;
    }

    config = pipeline->config;
    depth_pipeline_init(pipeline, &config);
}
