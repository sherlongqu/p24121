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
