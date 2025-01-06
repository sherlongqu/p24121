#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include <math.h>
#include <stdio.h>

extern int g_checks;
extern int g_failures;

#define CHECK(cond)                                                           \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failures++;                                                     \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
        }                                                                     \
    } while (0)

#define CHECK_NEAR(actual, expected, tolerance)                               \
    do {                                                                      \
        double check_actual_ = (double)(actual);                              \
        double check_expected_ = (double)(expected);                          \
        double check_tolerance_ = (double)(tolerance);                        \
        g_checks++;                                                           \
        if (fabs(check_actual_ - check_expected_) > check_tolerance_) {       \
            g_failures++;                                                     \
            fprintf(stderr,                                                   \
                    "FAIL %s:%d: %s = %.9f, expected %.9f +/- %.9f\n",        \
                    __FILE__, __LINE__, #actual, check_actual_,               \
                    check_expected_, check_tolerance_);                       \
        }                                                                     \
    } while (0)

#define RUN_TEST(fn)                                                          \
    do {                                                                      \
        int before_ = g_failures;                                             \
        fn();                                                                 \
        printf("  %-42s %s\n", #fn, before_ == g_failures ? "ok" : "FAILED"); \
    } while (0)

#endif /* TEST_UTIL_H */
