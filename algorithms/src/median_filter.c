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

float median_filter_median(const median_filter_t *filter)
{
    float sorted[MEDIAN_MAX_WINDOW];
    uint8_t n;
    uint8_t i;
    uint8_t j;

    if (filter == NULL || filter->count == 0) {
        return 0.0f;
    }

    n = filter->count;
    for (i = 0; i < n; ++i) {
        sorted[i] = filter->buf[i];
    }

    /* Insertion sort: n <= 15, so this is cheaper than a general sort. */
    for (i = 1; i < n; ++i) {
        float key = sorted[i];
        j = i;
        while (j > 0 && sorted[j - 1] > key) {
            sorted[j] = sorted[j - 1];
            --j;
        }
        sorted[j] = key;
    }

    if ((n & 1u) != 0u) {
        return sorted[n / 2u];
    }
    return 0.5f * (sorted[n / 2u - 1u] + sorted[n / 2u]);
}

uint8_t median_filter_count(const median_filter_t *filter)
{
    return filter == NULL ? 0 : filter->count;
}
