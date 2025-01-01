#include "test_util.h"

#include "depth/calibration.h"

#include <math.h>

static float reference_depth(float p_kpa, float temp_c, float t_ref)
{
    const float c0 = -0.010f;
    const float c1 = 0.1020f;
    const float c2 = 0.0004f;
    const float c3 = -1.5e-6f;
    float dt = temp_c - t_ref;
    return c0 + c1 * p_kpa + c2 * dt + c3 * p_kpa * dt;
}

void test_calibration(void)
{
    calibration_set_t set;
    calibration_result_t result;
    float pressures[6] = {0.0f, 20.0f, 50.0f, 100.0f, 150.0f, 200.0f};
    float temps[6] = {10.0f, 14.0f, 18.0f, 22.0f, 26.0f, 30.0f};
    int i;
    int j;
    int rc;

    calibration_set_init(&set, 20.0f);
    CHECK_NEAR(set.t_ref_c, 20.0f, 1e-6f);

    for (i = 0; i < 6; ++i) {
        for (j = 0; j < 6; ++j) {
            rc = calibration_add(&set, pressures[i], temps[j],
                                 reference_depth(pressures[i], temps[j], 20.0f));
            CHECK(rc == 0);
        }
    }
    CHECK(set.count == 36);

    rc = calibration_fit(&set, &result);
    CHECK(rc == 0);
    CHECK(result.n == 36);
    CHECK(result.interaction_disabled == 0);
    CHECK_NEAR(result.model.c0, -0.010f, 1e-3f);
    CHECK_NEAR(result.model.c1, 0.1020f, 1e-4f);
    CHECK_NEAR(result.model.c2, 0.0004f, 1e-5f);
    CHECK_NEAR(result.model.c3, -1.5e-6f, 1e-7f);
    CHECK(result.rmse_m < 1e-4f);
    CHECK(result.r2 > 0.9999f);

    CHECK_NEAR(calibration_apply(&result, 100.0f, 20.0f),
               reference_depth(100.0f, 20.0f, 20.0f), 1e-3f);

    /* Noisy data still fits within a few millimetres. */
    calibration_set_init(&set, 20.0f);
    for (i = 0; i < 6; ++i) {
        for (j = 0; j < 6; ++j) {
            float noise = 0.002f * sinf((float)(i * 7 + j * 13));
            calibration_add(&set, pressures[i], temps[j],
                            reference_depth(pressures[i], temps[j], 20.0f) + noise);
        }
    }
    CHECK(calibration_fit(&set, &result) == 0);
    CHECK(result.rmse_m < 0.004f);
    CHECK(result.max_error_m < 0.008f);

    /* Fewer than five samples is rejected. */
    calibration_set_init(&set, 20.0f);
    for (i = 0; i < 4; ++i) {
        calibration_add(&set, pressures[i], 20.0f, pressures[i] * 0.1f);
    }
    CHECK(calibration_fit(&set, &result) == -1);
}
