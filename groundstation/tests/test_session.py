import json
import tempfile
import unittest
from pathlib import Path

from depthstation import protocol as p
from depthstation.session import (
    MissionSession,
    Recorder,
    ReplayTransport,
    read_dslog,
    utc_iso,
)


def make_depth(index: int, depth: float) -> p.DepthSample:
    return p.DepthSample(
        timestamp_us=1735689600000000 + index * 200000,
        depth_m=depth,
        raw_depth_m=depth + 0.02,
        pressure_mbar=1013.25 + depth * 100.0,
        air_pressure_mbar=1013.25,
        water_temp_c=18.5,
        quality=0.95,
        flags=0x0003,
    )


class SessionTest(unittest.TestCase):
    def setUp(self):
        self.session = MissionSession()
        self.session.add_hello(p.Hello(0x0100, 42, 0x24121001, 0x1F))
        self.session.add_gnss(p.GnssFix(
            1735689600000000, 31.230416, 121.473701, 4.5, 0.021, 0.034, 4, 28))
        for index, depth in enumerate([0.0, 2.0, 5.0, 5.2, 3.0]):
            self.session.add_depth(make_depth(index, depth))
        self.session.add_event(1735689600400000, p.Event(
            1735689600400000, p.EventCode.DEPTH_STABLE, 0, 5.2))

    def test_summary(self):
        summary = self.session.summary()
        self.assertEqual(summary["samples"], 5)
        self.assertAlmostEqual(summary["max_depth_m"], 5.2)
        self.assertAlmostEqual(summary["duration_s"], 0.8)
        self.assertEqual(summary["rtk_fixed_samples"], 5)
        self.assertEqual(summary["events"], 1)
        self.assertEqual(summary["firmware"], "1.0.42")

    def test_csv_export(self):
        with tempfile.TemporaryDirectory() as folder:
            path = self.session.to_csv(Path(folder) / "mission.csv")
            lines = path.read_text(encoding="utf-8").splitlines()
        self.assertEqual(len(lines), 6)
        self.assertTrue(lines[0].startswith("timestamp_utc,timestamp_us"))
        self.assertIn("31.230416000", lines[1])
        self.assertIn("5.2000", lines[4])

    def test_geojson_export(self):
        with tempfile.TemporaryDirectory() as folder:
            path = self.session.to_geojson(Path(folder) / "mission.geojson")
            data = json.loads(path.read_text(encoding="utf-8"))
        self.assertEqual(data["type"], "FeatureCollection")
        self.assertEqual(len(data["features"]), 6)  # track + 5 points
        self.assertEqual(data["features"][0]["geometry"]["type"], "LineString")
        sounding = data["features"][-1]["properties"]
        self.assertEqual(sounding["kind"], "sounding")
        self.assertAlmostEqual(sounding["bottom_elevation_m"], 1.5, places=3)
        self.assertEqual(data["properties"]["summary"]["samples"], 5)

    def test_timestamps(self):
        self.assertTrue(utc_iso(1735689600000000).startswith("2025-01-01T00:00:00"))
        self.assertEqual(self.session.station_count, 1)

    def test_clear(self):
        self.session.clear()
        self.assertEqual(self.session.samples, [])
        self.assertIsNone(self.session.hello)
        self.assertEqual(self.session.summary()["samples"], 0)


