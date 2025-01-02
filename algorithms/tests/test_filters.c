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
