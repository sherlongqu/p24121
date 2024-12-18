#include "depth/depth_model.h"

#include <math.h>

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

float depth_medium_density(const depth_medium_t *medium)
{
    float t;
    float salinity;
    float freshwater;
    float a;

    if (medium == NULL) {
        return 998.2f;
    }

    t = clampf(medium->water_temp_c, -2.0f, 40.0f);
    salinity = clampf(medium->salinity_ppt, 0.0f, 50.0f);

    /* UNESCO freshwater density approximation, valid to about 0.01 kg/m3. */
    a = (t + 288.9414f) / (508929.2f * (t + 68.12963f));
    freshwater = 1000.0f * (1.0f - a * (t - 3.9863f) * (t - 3.9863f));

    return freshwater + 0.8f * salinity;
}

float depth_from_pressure(float gauge_pa, const depth_medium_t *medium)
{
    float rho;
    float g;

    if (medium == NULL) {
        return 0.0f;
    }

    rho = depth_medium_density(medium);
    g = medium->gravity_mps2 > 0.0f ? medium->gravity_mps2 : DEPTH_GRAVITY_MPS2;
    return gauge_pa / (rho * g);
}

float depth_pressure_from_depth(float depth_m, const depth_medium_t *medium)
{
    float rho;
    float g;

    if (medium == NULL) {
        return 0.0f;
    }

    rho = depth_medium_density(medium);
    g = medium->gravity_mps2 > 0.0f ? medium->gravity_mps2 : DEPTH_GRAVITY_MPS2;
    return depth_m * rho * g;
}

void depth_calibration_default(depth_calibration_t *cal, float t_ref_c)
{
    depth_medium_t medium;

    if (cal == NULL) {
        return;
    }

    medium.salinity_ppt = 0.0f;
    medium.water_temp_c = t_ref_c;
    medium.gravity_mps2 = DEPTH_GRAVITY_MPS2;

    cal->c0 = 0.0f;
    cal->c1 = 1000.0f / (depth_medium_density(&medium) * DEPTH_GRAVITY_MPS2);
    cal->c2 = 0.0f;
    cal->c3 = 0.0f;
    cal->t_ref_c = t_ref_c;
}

float depth_calibration_apply(const depth_calibration_t *cal,
                              float p_kpa,
                              float water_temp_c)
{
    float dt;

    if (cal == NULL) {
        return 0.0f;
    }

    dt = water_temp_c - cal->t_ref_c;
    return cal->c0 + cal->c1 * p_kpa + cal->c2 * dt + cal->c3 * p_kpa * dt;
}

float depth_tether_vertical(float line_m, float tilt_deg)
{
    float rad;

    if (line_m <= 0.0f) {
        return 0.0f;
    }
    rad = tilt_deg * 0.017453292519943295f;
    return line_m * cosf(rad);
}

float depth_bottom_elevation(float water_surface_elevation_m, float depth_m)
{
    return water_surface_elevation_m - depth_m;
}
