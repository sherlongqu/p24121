#ifndef DEPTH_MODEL_H
#define DEPTH_MODEL_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DEPTH_GRAVITY_MPS2 9.80665f
#define DEPTH_REF_TEMP_C 20.0f

/*
 * Four-term pressure/temperature compensation:
 *
 *   depth = c0 + c1*p_kpa + c2*(T - t_ref) + c3*p_kpa*(T - t_ref)
 *
 * p_kpa is gauge pressure: (p_water_mbar - p_air_mbar) / 10.
 */
typedef struct {
    float c0;
    float c1;
    float c2;
    float c3;
    float t_ref_c;
} depth_calibration_t;

typedef struct {
    float salinity_ppt;
    float water_temp_c;
    float gravity_mps2;
} depth_medium_t;

/* Freshwater density from the UNESCO polynomial, plus a linear salinity term. */
float depth_medium_density(const depth_medium_t *medium);

/* Hydrostatic depth from gauge pressure in pascals. Negative gauge -> negative depth. */
float depth_from_pressure(float gauge_pa, const depth_medium_t *medium);

/* Inverse of depth_from_pressure. */
float depth_pressure_from_depth(float depth_m, const depth_medium_t *medium);

/* Set calibration to the nominal fresh-water pressure-to-depth scale at t_ref. */
void depth_calibration_default(depth_calibration_t *cal, float t_ref_c);

/* Evaluate the calibrated depth. p_kpa may be negative near the surface. */
float depth_calibration_apply(const depth_calibration_t *cal,
                              float p_kpa,
                              float water_temp_c);

/* Vertical component of a tilted tether. */
float depth_tether_vertical(float line_m, float tilt_deg);

/* Bottom elevation from water-surface elevation and measured depth. */
float depth_bottom_elevation(float water_surface_elevation_m, float depth_m);

#ifdef __cplusplus
}
#endif

#endif /* DEPTH_MODEL_H */
