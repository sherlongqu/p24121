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
