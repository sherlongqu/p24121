#ifndef MEDIAN_FILTER_H
#define MEDIAN_FILTER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MEDIAN_MAX_WINDOW 15

typedef struct {
    float buf[MEDIAN_MAX_WINDOW];
    uint8_t window;
    uint8_t count;
    uint8_t head;
} median_filter_t;

/* window is clamped to [1, MEDIAN_MAX_WINDOW]. */
void median_filter_init(median_filter_t *filter, uint8_t window);
void median_filter_reset(median_filter_t *filter);

/* Insert a sample and return the median of the current window. */
float median_filter_push(median_filter_t *filter, float value);

/* Median without modifying the filter. Returns 0 for an empty filter. */
float median_filter_median(const median_filter_t *filter);

uint8_t median_filter_count(const median_filter_t *filter);

#ifdef __cplusplus
}
#endif

#endif /* MEDIAN_FILTER_H */
