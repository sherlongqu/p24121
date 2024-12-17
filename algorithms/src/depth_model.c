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
