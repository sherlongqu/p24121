#include "test_util.h"

#include <stdio.h>

int g_checks = 0;
int g_failures = 0;

void test_depth_model(void);
void test_median_filter(void);
void test_kalman_filter(void);
void test_ring_buffer(void);
void test_calibration(void);
void test_depth_pipeline(void);

int main(void)
{
    printf("algorithms test suite\n");
    RUN_TEST(test_depth_model);
    RUN_TEST(test_median_filter);
    RUN_TEST(test_kalman_filter);
    RUN_TEST(test_ring_buffer);
    RUN_TEST(test_calibration);
    RUN_TEST(test_depth_pipeline);

    printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
