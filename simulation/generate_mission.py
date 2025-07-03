#!/usr/bin/env python3
"""Generate a deterministic synthetic mission and a replayable .dslog.

The synthetic cast descends to 14.2 m, holds for 30 s and ascends. It injects
wave noise, a pressure outlier and a small air-reference fluctuation, then
encodes the exact AeroLink frames the payload would transmit.

Usage:
    python3 simulation/generate_mission.py [output-directory]
"""

from __future__ import annotations

import math
import random
import sys
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "groundstation" / "src"))

from depthstation import protocol as p  # noqa: E402
from depthstation.session import MissionSession, Recorder  # noqa: E402

START = datetime(2025, 6, 18, 9, 12, tzinfo=timezone.utc)
START_US = int(START.timestamp() * 1_000_000)
SAMPLE_HZ = 20
DEPTH_TX_HZ = 5
AIR_MBAR = 1013.25
SALINITY = 0.0


def true_depth(t: float) -> float:
    if t < 5.0:
        return 0.0
    if t < 25.0:
        return 14.2 * (t - 5.0) / 20.0
    if t < 55.0:
        return 14.2
    if t < 70.0:
        return 14.2 * (1.0 - (t - 55.0) / 15.0)
    return 0.0


def mission_state(t: float) -> int:
    if t < 5.0:
        return p.MissionState.IDLE
    if t < 25.0:
        return p.MissionState.DEPLOYING
    if t < 27.0:
        return p.MissionState.SETTLING
    if t < 55.0:
        return p.MissionState.MEASURING
    if t < 70.0:
        return p.MissionState.RETRACTING
    return p.MissionState.COMPLETE


def density(temp_c: float, salinity: float) -> float:
    t = temp_c
    a = (t + 288.9414) / (508929.2 * (t + 68.12963))
    return 1000.0 * (1.0 - a * (t - 3.9863) ** 2) + 0.8 * salinity


def build() -> tuple[list[tuple[int, bytes]], MissionSession, list[str]]:
    rng = random.Random(24121)
    session = MissionSession()
    events: list[tuple[int, bytes]] = []
    csv_rows: list[str] = []

    session.add_hello(p.Hello(0x0100, 42, 0x24121001, 0x1F))
    events.append((START_US, p.encode_message(
        p.Hello(0x0100, 42, 0x24121001, 0x1F), 0,
        p.FLAG_SIMULATED)))

    total_s = 72.0
    dt = 1.0 / SAMPLE_HZ
    depth_samples_sent = 0
    last_depth_tx = -1.0
    last_gnss_tx = -1.0
    last_status_tx = -1.0
    previous_state = -1
    lat0, lon0 = 31.230416, 121.473701
    depth = 0.0
    air = AIR_MBAR
    temp = 18.4

    csv_rows.append("p_water_mbar,p_air_mbar,temp_c,dt_s,depth_true_m")
    for index in range(int(total_s * SAMPLE_HZ) + 1):
        t = index * dt
        now_us = START_US + int(round(t * 1e6))
        depth = true_depth(t)
        air = AIR_MBAR + 0.28 * math.sin(2 * math.pi * 0.09 * t) + 0.02 * rng.uniform(-1, 1)
        temp = 18.4 + 0.25 * math.sin(2 * math.pi * 0.01 * t) + 0.02 * rng.uniform(-1, 1)
        rho = density(temp, SALINITY)

        measured = depth
        if depth > 0.0:
            measured += 0.008 * math.sin(2 * math.pi * 0.42 * t)
            measured += 0.004 * math.sin(2 * math.pi * 0.17 * t + 1.1)
            measured += 0.0015 * rng.uniform(-1, 1)
        if index == 900:
            measured += 3.5  # single pressure spike, rejected by the median
        measured = max(0.0, measured)
        water_mbar = air + rho * 9.80665 * measured * 0.01
        csv_rows.append(f"{water_mbar:.4f},{air:.4f},{temp:.4f},{1.0 / SAMPLE_HZ:.3f},{depth:.4f}")

        lat = lat0 + 2.5e-7 * math.sin(2 * math.pi * 0.02 * t)
        lon = lon0 + 2.5e-7 * math.cos(2 * math.pi * 0.017 * t)
        fix = p.GnssFix(now_us, lat, lon, 4.5, 0.021, 0.034, 4, 28)
        session.add_gnss(fix)

        if t - last_gnss_tx >= 1.0:
            events.append((now_us, p.encode_message(fix, int(t), p.FLAG_SIMULATED)))
            last_gnss_tx = t

        state = mission_state(t)
        if state != previous_state and state != p.MissionState.IDLE:
            event_map = {
                p.MissionState.DEPLOYING: p.EventCode.DEPLOY_STARTED,
                p.MissionState.SETTLING: p.EventCode.BOTTOM_REACHED,
                p.MissionState.MEASURING: p.EventCode.DEPTH_STABLE,
                p.MissionState.RETRACTING: p.EventCode.MEASURE_COMPLETE,
                p.MissionState.COMPLETE: p.EventCode.MISSION_COMPLETE,
            }
            code = event_map.get(state)
            if code is not None:
                event = p.Event(now_us, int(code), 0, depth)
                events.append((now_us, p.encode_message(event, int(t), p.FLAG_SIMULATED)))
                session.add_event(now_us, event)
        previous_state = state

        if t - last_depth_tx >= 1.0 / DEPTH_TX_HZ:
            stable = 27.0 <= t < 70.0
            flags = 0x0002 | (0x0001 if stable else 0) | 0x0010
            sample = p.DepthSample(now_us, depth, measured, water_mbar, air, temp,
                                   0.94 if stable else 0.78, flags)
            events.append((now_us, p.encode_message(sample, depth_samples_sent,
                                                    p.FLAG_SIMULATED)))
            session.add_depth(sample)
            depth_samples_sent += 1
            last_depth_tx = t

        if t - last_status_tx >= 1.0:
            status = p.Status(int(t * 1000), int(state), 24600, -63, 44,
                              depth_samples_sent, 1, depth + 0.15, 0)
            events.append((now_us, p.encode_message(status, int(t), p.FLAG_SIMULATED)))
            last_status_tx = t

    events.sort(key=lambda item: item[0])
    return events, session, csv_rows


def main() -> int:
    output = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "data"
    output.mkdir(parents=True, exist_ok=True)
    events, session, csv_rows = build()

    dslog = output / "sample_mission.dslog"
    with Recorder(dslog) as recorder:
        for timestamp_us, frame in events:
            recorder.write_frame(frame, "rx", timestamp_us)

    session.to_csv(output / "sample_mission.csv")
    (output / "sample_pressure.csv").write_text("\n".join(csv_rows) + "\n",
                                                encoding="utf-8")
    print(f"wrote {dslog} ({len(events)} frames)")
    print(f"wrote {output / 'sample_mission.csv'} ({len(session.samples)} soundings)")
    print(f"wrote {output / 'sample_pressure.csv'} ({len(csv_rows) - 1} samples)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
