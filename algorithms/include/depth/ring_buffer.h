#ifndef DEPTH_RING_BUFFER_H
#define DEPTH_RING_BUFFER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DEPTH_RING_CAPACITY 256

typedef struct {
    float data[DEPTH_RING_CAPACITY];
    uint16_t head;
    uint16_t count;
} depth_ring_t;

void depth_ring_init(depth_ring_t *ring);
void depth_ring_reset(depth_ring_t *ring);
void depth_ring_push(depth_ring_t *ring, float value);

/* Number of valid samples (the ring keeps the newest ones). */
uint16_t depth_ring_count(const depth_ring_t *ring);

/* Statistics over the newest min(count, window) samples; window 0 means all. */
float depth_ring_mean(const depth_ring_t *ring, uint16_t window);
float depth_ring_stddev(const depth_ring_t *ring, uint16_t window);
float depth_ring_min(const depth_ring_t *ring, uint16_t window);
float depth_ring_max(const depth_ring_t *ring, uint16_t window);

#ifdef __cplusplus
}
#endif

#endif /* DEPTH_RING_BUFFER_H */
