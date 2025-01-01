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

int depth_pipeline_push(depth_pipeline_t *pipeline,
                        float water_mbar,
                        float air_mbar,
                        float water_temp_c,
                        float dt_s,
                        depth_output_t *output)
{
    float p_kpa;
    float calibrated;
    float median_depth;
    float noise;
    float reject_ratio;
    float dt_ms;
    int status;

    if (pipeline == NULL || output == NULL) {
        return -1;
    }
    if (!isfinite(water_mbar) || !isfinite(air_mbar)
        || !isfinite(water_temp_c) || !isfinite(dt_s) || dt_s <= 0.0f) {
        return -1;
    }

    p_kpa = (water_mbar - air_mbar) / 10.0f;

    pipeline->config.medium.water_temp_c = water_temp_c;

    calibrated = depth_calibration_apply(&pipeline->config.calibration,
                                         p_kpa,
                                         water_temp_c);

    median_depth = median_filter_push(&pipeline->median, calibrated);

    depth_kalman_predict(&pipeline->kalman, dt_s);
    status = depth_kalman_update(&pipeline->kalman, median_depth);
    pipeline->samples++;

    if (status != 0) {
        pipeline->rejected++;
    }
    pipeline->last_rejected = (status != 0);

    if (status != 1) {
        depth_ring_push(&pipeline->history, calibrated);
    }
    noise = depth_ring_stddev(&pipeline->history, 32);
    reject_ratio = pipeline->samples > 0
                       ? (float)pipeline->rejected / (float)pipeline->samples
                       : 0.0f;

    pipeline->quality = (1.0f / (1.0f + noise / 0.02f))
                        * (1.0f - 0.5f * reject_ratio);
    pipeline->quality = clampf(pipeline->quality, 0.05f, 1.0f);

    pipeline->depth = pipeline->kalman.depth;
    pipeline->velocity = pipeline->kalman.velocity;

    dt_ms = clampf(dt_s, 0.0f, 0.2f) * 1000.0f;
    if (pipeline->history.count >= 10
        && fabsf(pipeline->velocity) < pipeline->config.stable_velocity_mps
        && noise < pipeline->config.stable_stddev_m) {
        pipeline->stable_ms += (uint32_t)dt_ms;
    } else {
        pipeline->stable_ms = 0;
    }
    pipeline->stable = pipeline->stable_ms >= pipeline->config.stable_hold_ms;

    if (pipeline->depth > pipeline->max_depth_m) {
        pipeline->max_depth_m = pipeline->depth;
    }
    if (pipeline->samples == 1 || pipeline->depth < pipeline->min_depth_m) {
        pipeline->min_depth_m = pipeline->depth;
    }

    output->depth_m = pipeline->depth > 0.0f ? pipeline->depth : 0.0f;
    output->raw_depth_m = median_depth;
    output->velocity_mps = pipeline->velocity;
    output->quality = pipeline->quality;
    output->pressure_mbar = water_mbar;
    output->air_pressure_mbar = air_mbar;
    output->water_temp_c = water_temp_c;
    output->stable = pipeline->stable;
    output->outlier_rejected = pipeline->last_rejected;
    output->stable_ms = pipeline->stable_ms;

    return 0;
}
