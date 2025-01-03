#include "test_util.h"

#include "depth/ring_buffer.h"

void test_ring_buffer(void)
{
    depth_ring_t ring;
    int i;

    depth_ring_init(&ring);
    CHECK(depth_ring_count(&ring) == 0);
    CHECK_NEAR(depth_ring_mean(&ring, 0), 0.0f, 1e-6f);

    depth_ring_push(&ring, 1.0f);
    depth_ring_push(&ring, 2.0f);
    depth_ring_push(&ring, 3.0f);
    CHECK(depth_ring_count(&ring) == 3);
    CHECK_NEAR(depth_ring_mean(&ring, 0), 2.0f, 1e-6f);
    CHECK_NEAR(depth_ring_mean(&ring, 2), 2.5f, 1e-6f);
    CHECK_NEAR(depth_ring_min(&ring, 0), 1.0f, 1e-6f);
    CHECK_NEAR(depth_ring_max(&ring, 0), 3.0f, 1e-6f);
    CHECK_NEAR(depth_ring_stddev(&ring, 0), 0.8164966f, 1e-5f);

    for (i = 0; i < DEPTH_RING_CAPACITY + 10; ++i) {
        depth_ring_push(&ring, (float)i);
    }
    CHECK(depth_ring_count(&ring) == DEPTH_RING_CAPACITY);
    CHECK_NEAR(depth_ring_max(&ring, 0), (float)(DEPTH_RING_CAPACITY + 9), 1e-6f);

    depth_ring_reset(&ring);
    CHECK(depth_ring_count(&ring) == 0);
}
