#include "test_util.h"

#include "depth/kalman.h"
#include "depth/median_filter.h"

void test_median_filter(void)
{
    median_filter_t filter;

    median_filter_init(&filter, 5);
    CHECK(median_filter_count(&filter) == 0);
    CHECK_NEAR(median_filter_median(&filter), 0.0f, 1e-6f);

    CHECK_NEAR(median_filter_push(&filter, 1.0f), 1.0f, 1e-6f);
    CHECK_NEAR(median_filter_push(&filter, 2.0f), 1.5f, 1e-6f);
    CHECK_NEAR(median_filter_push(&filter, 9.0f), 2.0f, 1e-6f);
    CHECK_NEAR(median_filter_push(&filter, 3.0f), 2.5f, 1e-6f);
    CHECK_NEAR(median_filter_push(&filter, 4.0f), 3.0f, 1e-6f);
    CHECK(median_filter_count(&filter) == 5);

    /* 1 is evicted; median of {2,9,3,4,5} is 4. */
    CHECK_NEAR(median_filter_push(&filter, 5.0f), 4.0f, 1e-6f);
    CHECK_NEAR(median_filter_push(&filter, 100.0f), 5.0f, 1e-6f);

    median_filter_reset(&filter);
    CHECK(median_filter_count(&filter) == 0);
    CHECK_NEAR(median_filter_push(&filter, -2.0f), -2.0f, 1e-6f);

    median_filter_init(&filter, 200);
    CHECK(filter.window == MEDIAN_MAX_WINDOW);
    median_filter_init(&filter, 0);
    CHECK(filter.window == 1);
}

void test_kalman_filter(void)
{
    depth_kalman_t filter;
    int status = 0;
    int i;
    float t;

    depth_kalman_init(&filter, 5.0f, 0.0004f);

    for (i = 0; i < 200; ++i) {
        depth_kalman_predict(&filter, 0.05f);
        status = depth_kalman_update(&filter, 5.0f);
        CHECK(status == 0);
    }
    CHECK_NEAR(filter.depth, 5.0f, 0.002f);
    CHECK_NEAR(filter.velocity, 0.0f, 0.005f);
    CHECK(filter.p00 > 0.0f);
    CHECK(filter.p11 > 0.0f);
    CHECK(fabsf(filter.p01) <= sqrtf(filter.p00 * filter.p11) + 1e-6f);

    /* A single large spike is gated and does not move the estimate. */
    depth_kalman_predict(&filter, 0.05f);
    status = depth_kalman_update(&filter, 50.0f);
    CHECK(status == 1);
    CHECK_NEAR(filter.depth, 5.0f, 0.02f);

    /* Consecutive outliers force re-acquisition at the new level. */
    {
        int reacquired = 0;
        for (i = 0; i < 6; ++i) {
            depth_kalman_predict(&filter, 0.05f);
            status = depth_kalman_update(&filter, 10.0f);
            if (status == 2) {
                reacquired = 1;
            }
        }
        CHECK(reacquired);
        CHECK_NEAR(filter.depth, 10.0f, 0.3f);
    }

    /* Constant-velocity tracking. */
    depth_kalman_init(&filter, 0.0f, 0.0004f);
    for (i = 1; i <= 400; ++i) {
        t = 0.05f * (float)i;
        depth_kalman_predict(&filter, 0.05f);
        status = depth_kalman_update(&filter, 0.5f * t);
        CHECK(status == 0);
    }
    CHECK_NEAR(filter.depth, 0.5f * t, 0.15f);
    CHECK_NEAR(filter.velocity, 0.5f, 0.08f);

    /* Zero dt must not change the state. */
    {
        float before = filter.depth;
        depth_kalman_predict(&filter, 0.0f);
        CHECK_NEAR(filter.depth, before, 1e-6f);
    }
}
