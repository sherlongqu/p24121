#include "depth/kalman.h"

#include <math.h>
#include <stddef.h>

static float finite_or(float v, float fallback);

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

void depth_kalman_init(depth_kalman_t *filter, float depth0, float meas_r)
{
    if (filter == NULL) {
        return;
    }

    filter->accel_q = 0.02f;
    filter->meas_r = (meas_r > 0.0f && isfinite(meas_r)) ? meas_r : 0.0004f;
    filter->gate_sigma = 4.0f;
    filter->max_rejects = 5;
    depth_kalman_reset(filter, depth0);
}

void depth_kalman_reset(depth_kalman_t *filter, float measurement)
{
    if (filter == NULL) {
        return;
    }

    filter->depth = finite_or(measurement, 0.0f);
    filter->velocity = 0.0f;
    filter->p00 = filter->meas_r;
    filter->p01 = 0.0f;
    filter->p11 = 0.01f;
    filter->reject_count = 0;
}

void depth_kalman_predict(depth_kalman_t *filter, float dt_s)
{
    float dt;
    float q;
    float p00;
    float p01;
    float p11;

    if (filter == NULL) {
        return;
    }

    dt = clampf(dt_s, 0.0f, 2.0f);
    if (dt <= 0.0f) {
        return;
    }

    q = filter->accel_q;

    filter->depth += dt * filter->velocity;

    p00 = filter->p00;
    p01 = filter->p01;
    p11 = filter->p11;

    /* P = F P F^T + Q, with the continuous white-acceleration Q. */
    filter->p00 = p00 + dt * (p01 + p01) + dt * dt * p11
                  + q * dt * dt * dt / 3.0f;
    filter->p01 = p01 + dt * p11 + q * dt * dt * 0.5f;
    filter->p11 = p11 + q * dt;

    if (filter->p00 < 1e-9f) {
        filter->p00 = 1e-9f;
    }
    if (filter->p11 < 1e-9f) {
        filter->p11 = 1e-9f;
    }
}

int depth_kalman_update(depth_kalman_t *filter, float measurement)
{
    float s;
    float innovation;
    float gate;
    float k0;
    float k1;
    float p00;
    float p01;
    float p11;
    float r;

    if (filter == NULL || !isfinite(measurement)) {
        return 1;
    }

    s = filter->p00 + filter->meas_r;
    if (!(s > 1e-12f)) {
        depth_kalman_reset(filter, measurement);
        return 2;
    }

    innovation = measurement - filter->depth;
    gate = filter->gate_sigma * sqrtf(s);

    if (gate > 0.0f && fabsf(innovation) > gate) {
        filter->rejects++;
        if (filter->reject_count < 255u) {
            filter->reject_count++;
        }
        if (filter->reject_count >= filter->max_rejects) {
            depth_kalman_reset(filter, measurement);
            return 2;
        }
        return 1;
    }

    filter->reject_count = 0;

    k0 = filter->p00 / s;
    k1 = filter->p01 / s;

    filter->depth += k0 * innovation;
    filter->velocity += k1 * innovation;

    /*
     * Joseph-form covariance update:
     * P = (I-KH) P (I-KH)^T + K R K^T.
     * Save the prior covariance before overwriting it.
     */
    p00 = filter->p00;
    p01 = filter->p01;
    p11 = filter->p11;
    r = filter->meas_r;

    filter->p00 = (1.0f - k0) * (1.0f - k0) * p00 + k0 * k0 * r;
    filter->p01 = (1.0f - k0) * (p01 - k1 * p00) + k0 * k1 * r;
    filter->p11 = p11 - 2.0f * k1 * p01 + k1 * k1 * p00 + k1 * k1 * r;

    /* Symmetry and positive definiteness are restored numerically. */
    if (!isfinite(filter->p00) || filter->p00 < 0.0f) {
        filter->p00 = r;
    }
    if (!isfinite(filter->p11) || filter->p11 < 0.0f) {
        filter->p11 = 1e-6f;
    }
    if (!isfinite(filter->p01) || fabsf(filter->p01) > sqrtf(filter->p00 * filter->p11)) {
        filter->p01 = 0.0f;
    }

    filter->updates++;
    return 0;
}

float depth_kalman_innovation_sigma(const depth_kalman_t *filter)
{
    float s;

    if (filter == NULL) {
        return 0.0f;
    }
    s = filter->p00 + filter->meas_r;
    if (!(s > 0.0f)) {
        return 0.0f;
    }
    return sqrtf(s);
}

static float finite_or(float v, float fallback)
{
    return isfinite(v) ? v : fallback;
}
