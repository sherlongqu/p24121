#ifndef CALIBRATION_H
#define CALIBRATION_H

#include <stdint.h>

#include "depth/depth_model.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CALIBRATION_MAX_SAMPLES 128
#define CALIBRATION_MIN_SAMPLES 5

typedef struct {
    float pressure_kpa;
    float water_temp_c;
    float reference_depth_m;
} calibration_sample_t;

typedef struct {
    calibration_sample_t samples[CALIBRATION_MAX_SAMPLES];
    uint16_t count;
    float t_ref_c;
} calibration_set_t;

typedef struct {
    depth_calibration_t model;
    float rmse_m;
    float max_error_m;
    float r2;
    uint16_t n;
    uint8_t interaction_disabled;
} calibration_result_t;

void calibration_set_init(calibration_set_t *set, float t_ref_c);

/* Returns 0 on success, -1 for invalid arguments, -2 when the set is full. */
int calibration_add(calibration_set_t *set,
                    float pressure_kpa,
                    float water_temp_c,
                    float reference_depth_m);

/*
 * Least-squares fit of the four-term model. If the interaction term makes the
 * normal matrix singular, the fit is retried with three terms and
 * result->interaction_disabled is set.
 *
 * Returns 0 on success, -1 on invalid arguments or insufficient samples.
 */
int calibration_fit(const calibration_set_t *set, calibration_result_t *result);

/* Convenience: evaluate a fitted result. */
float calibration_apply(const calibration_result_t *result,
                        float pressure_kpa,
                        float water_temp_c);

#ifdef __cplusplus
}
#endif

#endif /* CALIBRATION_H */
