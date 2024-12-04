#ifndef DEPTH_PIPELINE_H
#define DEPTH_PIPELINE_H

#include <stdbool.h>
#include <stdint.h>

#include "depth/calibration.h"
#include "depth/depth_model.h"
#include "depth/kalman.h"
#include "depth/median_filter.h"
#include "depth/ring_buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    depth_medium_t medium;
    depth_calibration_t calibration;
    uint8_t median_window;
    float kalman_accel_q;
    float kalman_meas_r;
    float gate_sigma;
    float stable_velocity_mps;
    float stable_stddev_m;
    uint32_t stable_hold_ms;
} depth_pipeline_config_t;

typedef struct {
    float depth_m;
    float raw_depth_m;
    float velocity_mps;
    float quality;
    float pressure_mbar;
    float air_pressure_mbar;
    float water_temp_c;
    bool stable;
    bool outlier_rejected;
    uint32_t stable_ms;
} depth_output_t;

typedef struct {
    depth_pipeline_config_t config;
    median_filter_t median;
    depth_kalman_t kalman;
    depth_ring_t history;
    float depth;
    float velocity;
    float quality;
    float min_depth_m;
    float max_depth_m;
    uint32_t samples;
    uint32_t rejected;
    uint32_t stable_ms;
    bool stable;
    bool last_rejected;
} depth_pipeline_t;

void depth_pipeline_config_default(depth_pipeline_config_t *config);

/* Returns 0 on success, -1 on invalid input. */
void depth_pipeline_init(depth_pipeline_t *pipeline,
                         const depth_pipeline_config_t *config);
void depth_pipeline_reset(depth_pipeline_t *pipeline);

/*
 * Push one differential pressure reading.
 *
 * water_mbar / air_mbar are absolute pressures, temp_c is water temperature and
 * dt_s is the time since the previous sample. Returns 0 on success, -1 on invalid
 * input (non-finite values or dt <= 0).
 */
int depth_pipeline_push(depth_pipeline_t *pipeline,
                        float water_mbar,
                        float air_mbar,
                        float water_temp_c,
                        float dt_s,
                        depth_output_t *output);

#ifdef __cplusplus
}
#endif

#endif /* DEPTH_PIPELINE_H */
