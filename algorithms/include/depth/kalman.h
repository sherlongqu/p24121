#ifndef DEPTH_KALMAN_H
#define DEPTH_KALMAN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Two-state constant-velocity Kalman filter for depth.
 *
 * State: x = [depth_m, vertical_velocity_mps]
 * Process model: white acceleration with spectral density q (m^2/s^3).
 * Measurement: depth only.
 */
typedef struct {
    float depth;
    float velocity;
    float p00;
    float p01;
    float p11;
    float accel_q;
    float meas_r;
    float gate_sigma;
    uint8_t reject_count;
    uint8_t max_rejects;
    uint32_t updates;
    uint32_t rejects;
} depth_kalman_t;

void depth_kalman_init(depth_kalman_t *filter, float depth0, float meas_r);

/* Re-initialise from a measurement, keeping configuration. */
void depth_kalman_reset(depth_kalman_t *filter, float measurement);

void depth_kalman_predict(depth_kalman_t *filter, float dt_s);

/*
 * Update with a depth measurement.
 * Returns 0 if accepted, 1 if gated as an outlier, 2 if re-acquired.
 */
int depth_kalman_update(depth_kalman_t *filter, float measurement);

/* sqrt(S), the innovation standard deviation in metres. */
float depth_kalman_innovation_sigma(const depth_kalman_t *filter);

#ifdef __cplusplus
}
#endif

#endif /* DEPTH_KALMAN_H */
