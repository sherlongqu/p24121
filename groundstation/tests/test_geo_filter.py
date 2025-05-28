import math
import unittest

from depthstation.filter import DepthKalman, median_filter, smooth_depths
from depthstation.geo import LocalFrame, bottom_elevation_m, haversine_m, track_length_m


class GeoTest(unittest.TestCase):
    def test_haversine_one_degree(self):
        distance = haversine_m(0.0, 0.0, 0.0, 1.0)
        self.assertAlmostEqual(distance, 111195.0, delta=50.0)

    def test_local_frame_roundtrip(self):
        frame = LocalFrame(31.230416, 121.473701)
        east, north = frame.to_local(31.2305, 121.4739)
        self.assertGreater(east, 0.0)
        self.assertGreater(north, 0.0)
        latitude, longitude = frame.from_local(east, north)
        self.assertAlmostEqual(latitude, 31.2305, places=9)
        self.assertAlmostEqual(longitude, 121.4739, places=9)

    def test_track_length(self):
        points = [(31.230416, 121.473701), (31.2305, 121.473701),
                  (31.2305, 121.4739)]
        length = track_length_m(points)
        self.assertGreater(length, 25.0)
        self.assertLess(length, 40.0)

    def test_bottom_elevation(self):
        self.assertAlmostEqual(bottom_elevation_m(4.5, 12.25), -7.75)


class FilterTest(unittest.TestCase):
    def test_median_removes_spike(self):
        values = [5.0, 5.01, 5.0, 20.0, 5.02, 4.99]
        filtered = median_filter(values, 5)
        self.assertLess(filtered[3], 5.1)
        self.assertAlmostEqual(filtered[-1], 5.01, places=2)

    def test_kalman_converges(self):
        kalman = DepthKalman(0.0)
        for _ in range(400):
            kalman.predict(0.05)
            kalman.update(5.0)
        self.assertAlmostEqual(kalman.depth, 5.0, delta=0.01)
        self.assertAlmostEqual(kalman.velocity, 0.0, delta=0.01)
        self.assertGreater(kalman.p00, 0.0)

    def test_smooth_depths(self):
        output = smooth_depths([5.0] * 100, window=5)
        self.assertEqual(len(output), 100)
        self.assertAlmostEqual(output[-1], 5.0, delta=0.01)

    def test_empty(self):
        self.assertEqual(smooth_depths([]), [])
        self.assertEqual(median_filter([], 5), [])
        with self.assertRaises(ValueError):
            median_filter([1.0], 0)


if __name__ == "__main__":
    unittest.main()
