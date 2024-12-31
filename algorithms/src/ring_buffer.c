#include "depth/ring_buffer.h"

#include <math.h>
#include <stddef.h>

void depth_ring_init(depth_ring_t *ring)
{
    uint16_t i;

    if (ring == NULL) {
        return;
    }
    ring->head = 0;
    ring->count = 0;
    for (i = 0; i < DEPTH_RING_CAPACITY; ++i) {
        ring->data[i] = 0.0f;
    }
}

void depth_ring_reset(depth_ring_t *ring)
{
    if (ring == NULL) {
        return;
    }
    ring->head = 0;
    ring->count = 0;
}

void depth_ring_push(depth_ring_t *ring, float value)
{
    if (ring == NULL) {
        return;
    }
    ring->data[ring->head] = value;
    ring->head = (uint16_t)((ring->head + 1u) % DEPTH_RING_CAPACITY);
    if (ring->count < DEPTH_RING_CAPACITY) {
        ring->count++;
    }
}

uint16_t depth_ring_count(const depth_ring_t *ring)
{
    return ring == NULL ? 0 : ring->count;
}

static uint16_t effective_window(const depth_ring_t *ring, uint16_t window)
{
    if (window == 0 || window > ring->count) {
        return ring->count;
    }
    return window;
}

float depth_ring_mean(const depth_ring_t *ring, uint16_t window)
{
    uint16_t n;
    uint16_t i;
    uint16_t index;
    double sum = 0.0;

    if (ring == NULL || ring->count == 0) {
        return 0.0f;
    }

    n = effective_window(ring, window);
    for (i = 0; i < n; ++i) {
        index = (uint16_t)((ring->head + DEPTH_RING_CAPACITY - 1u - i) % DEPTH_RING_CAPACITY);
        sum += ring->data[index];
    }
    return (float)(sum / n);
}
