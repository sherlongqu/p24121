#include "depth/median_filter.h"

#include <stddef.h>

void median_filter_init(median_filter_t *filter, uint8_t window)
{
    uint8_t i;

    if (filter == NULL) {
        return;
    }
    if (window == 0) {
        window = 1;
    }
    if (window > MEDIAN_MAX_WINDOW) {
        window = MEDIAN_MAX_WINDOW;
    }

    filter->window = window;
    filter->count = 0;
    filter->head = 0;
    for (i = 0; i < MEDIAN_MAX_WINDOW; ++i) {
        filter->buf[i] = 0.0f;
    }
}

void median_filter_reset(median_filter_t *filter)
{
    uint8_t i;

    if (filter == NULL) {
        return;
    }
    filter->count = 0;
    filter->head = 0;
    for (i = 0; i < MEDIAN_MAX_WINDOW; ++i) {
        filter->buf[i] = 0.0f;
    }
}

float median_filter_push(median_filter_t *filter, float value)
{
    if (filter == NULL) {
        return 0.0f;
    }

    filter->buf[filter->head] = value;
    filter->head = (uint8_t)((filter->head + 1u) % filter->window);
    if (filter->count < filter->window) {
        filter->count++;
    }

    return median_filter_median(filter);
}
