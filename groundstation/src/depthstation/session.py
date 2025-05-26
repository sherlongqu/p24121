"""Mission data model, recording and export."""

from __future__ import annotations

import base64
import csv
import json
import math
import os
import time
from dataclasses import asdict, dataclass
from datetime import datetime, timezone
from pathlib import Path
from typing import Iterable, Iterator, Sequence

from . import geo
from .protocol import DepthSample, Event, GnssFix, Hello, Status


def utc_iso(timestamp_us: int) -> str:
    return datetime.fromtimestamp(timestamp_us / 1_000_000, tz=timezone.utc).isoformat(
        timespec="milliseconds")


@dataclass(frozen=True)
class Sounding:
    timestamp_us: int
    depth_m: float
    raw_depth_m: float
    pressure_mbar: float
    air_pressure_mbar: float
    water_temp_c: float
    quality: float
    flags: int
    latitude_deg: float | None
    longitude_deg: float | None
    altitude_msl_m: float | None
    fix_type: int

    @property
    def stable(self) -> bool:
        return bool(self.flags & 0x0001)

    @property
    def simulated(self) -> bool:
        return bool(self.flags & 0x0010)


class MissionSession:
    def __init__(self) -> None:
        self.samples: list[Sounding] = []
        self.events: list[tuple[int, Event]] = []
        self.hello: Hello | None = None
        self.status: Status | None = None
        self.latest_gnss: GnssFix | None = None
        self.recording_path: Path | None = None

    def clear(self) -> None:
        self.samples.clear()
        self.events.clear()
        self.hello = None
        self.status = None
        self.latest_gnss = None

    def add_hello(self, hello: Hello) -> None:
        self.hello = hello

    def add_status(self, status: Status) -> None:
        self.status = status

    def add_gnss(self, fix: GnssFix) -> None:
        self.latest_gnss = fix

    def add_event(self, timestamp_us: int, event: Event) -> None:
        self.events.append((timestamp_us, event))

    def add_depth(self, sample: DepthSample) -> Sounding:
        gnss = self.latest_gnss
        sounding = Sounding(
            timestamp_us=sample.timestamp_us,
            depth_m=sample.depth_m,
            raw_depth_m=sample.raw_depth_m,
            pressure_mbar=sample.pressure_mbar,
            air_pressure_mbar=sample.air_pressure_mbar,
            water_temp_c=sample.water_temp_c,
            quality=sample.quality,
            flags=sample.flags,
            latitude_deg=gnss.latitude_deg if gnss else None,
            longitude_deg=gnss.longitude_deg if gnss else None,
            altitude_msl_m=gnss.altitude_msl_m if gnss else None,
            fix_type=gnss.fix_type if gnss else 0,
        )
        self.samples.append(sounding)
        return sounding

    @property
    def last_sounding(self) -> Sounding | None:
        return self.samples[-1] if self.samples else None

    @property
    def duration_s(self) -> float:
        if len(self.samples) < 2:
            return 0.0
        return (self.samples[-1].timestamp_us - self.samples[0].timestamp_us) / 1e6

    @property
    def max_depth_m(self) -> float:
        return max((sample.depth_m for sample in self.samples), default=0.0)

    @property
    def mean_depth_m(self) -> float:
        if not self.samples:
            return 0.0
        return sum(sample.depth_m for sample in self.samples) / len(self.samples)

    @property
    def fixed_point_count(self) -> int:
        return sum(1 for sample in self.samples if sample.fix_type == 4)

    @property
    def track_distance_m(self) -> float:
        points = [(sample.latitude_deg, sample.longitude_deg)
                  for sample in self.samples
                  if sample.latitude_deg is not None
                  and sample.longitude_deg is not None]
        return geo.track_length_m(points)

    @property
    def station_count(self) -> int:
        positions = {(round(sample.latitude_deg, 5), round(sample.longitude_deg, 5))
                     for sample in self.samples
                     if sample.latitude_deg is not None
                     and sample.longitude_deg is not None}
        return len(positions)

    def summary(self) -> dict:
        return {
            "samples": len(self.samples),
            "duration_s": round(self.duration_s, 2),
            "max_depth_m": round(self.max_depth_m, 3),
            "mean_depth_m": round(self.mean_depth_m, 3),
            "track_distance_m": round(self.track_distance_m, 2),
            "stations": self.station_count,
            "rtk_fixed_samples": self.fixed_point_count,
            "events": len(self.events),
            "device_id": f"0x{self.hello.device_id:08X}" if self.hello else None,
            "firmware": (f"{self.hello.version >> 8}.{self.hello.version & 0xFF}"
                         f".{self.hello.build}" if self.hello else None),
        }

    def default_filename(self, prefix: str = "mission") -> str:
        stamp = datetime.now(tz=timezone.utc).strftime("%Y%m%dT%H%M%SZ")
        return f"{prefix}_{stamp}"

    def to_csv(self, path: str | os.PathLike[str]) -> Path:
        destination = Path(path)
        destination.parent.mkdir(parents=True, exist_ok=True)
        with destination.open("w", newline="", encoding="utf-8") as handle:
            writer = csv.writer(handle)
            writer.writerow([
                "timestamp_utc", "timestamp_us", "latitude_deg", "longitude_deg",
                "altitude_msl_m", "fix_type", "depth_m", "raw_depth_m",
                "pressure_mbar", "air_pressure_mbar", "water_temp_c", "quality",
                "flags", "stable", "simulated",
            ])
            for sample in self.samples:
                writer.writerow([
                    utc_iso(sample.timestamp_us), sample.timestamp_us,
                    "" if sample.latitude_deg is None else f"{sample.latitude_deg:.9f}",
                    "" if sample.longitude_deg is None else f"{sample.longitude_deg:.9f}",
                    "" if sample.altitude_msl_m is None else f"{sample.altitude_msl_m:.3f}",
                    sample.fix_type, f"{sample.depth_m:.4f}",
                    f"{sample.raw_depth_m:.4f}", f"{sample.pressure_mbar:.3f}",
                    f"{sample.air_pressure_mbar:.3f}", f"{sample.water_temp_c:.3f}",
                    f"{sample.quality:.3f}", sample.flags,
                    int(sample.stable), int(sample.simulated),
                ])
        return destination

    def to_geojson(self, path: str | os.PathLike[str]) -> Path:
        destination = Path(path)
        destination.parent.mkdir(parents=True, exist_ok=True)
        positioned = [sample for sample in self.samples
                      if sample.latitude_deg is not None
                      and sample.longitude_deg is not None]
        features = []
        if len(positioned) >= 2:
            features.append({
                "type": "Feature",
                "geometry": {
                    "type": "LineString",
                    "coordinates": [[sample.longitude_deg, sample.latitude_deg]
                                    for sample in positioned],
                },
                "properties": {"kind": "track"},
            })
        for index, sample in enumerate(positioned):
            properties = {
                "kind": "sounding",
                "index": index,
                "timestamp_utc": utc_iso(sample.timestamp_us),
                "depth_m": round(sample.depth_m, 4),
                "raw_depth_m": round(sample.raw_depth_m, 4),
                "water_temp_c": round(sample.water_temp_c, 3),
                "quality": round(sample.quality, 3),
                "fix_type": sample.fix_type,
                "stable": sample.stable,
            }
            if sample.altitude_msl_m is not None:
                properties["water_surface_elevation_m"] = round(sample.altitude_msl_m, 3)
                properties["bottom_elevation_m"] = round(
                    geo.bottom_elevation_m(sample.altitude_msl_m, sample.depth_m), 3)
            features.append({
                "type": "Feature",
                "geometry": {
                    "type": "Point",
                    "coordinates": [sample.longitude_deg, sample.latitude_deg],
                },
                "properties": properties,
            })
        collection = {
            "type": "FeatureCollection",
            "features": features,
            "properties": {
                "generator": "AeroDepth ground station",
                "summary": self.summary(),
            },
        }
        destination.write_text(json.dumps(collection, indent=2), encoding="utf-8")
        return destination


class Recorder:
    """Append-only JSONL recording of raw AeroLink frames."""

    FORMAT = "aerodepth-dslog"
    VERSION = 1

    def __init__(self, path: str | os.PathLike[str]) -> None:
        self.path = Path(path)
        self.path.parent.mkdir(parents=True, exist_ok=True)
        self._handle = self.path.open("w", encoding="utf-8")
        header = {
            "format": self.FORMAT,
            "version": self.VERSION,
            "created_us": int(time.time() * 1_000_000),
        }
        self._handle.write(json.dumps(header) + "\n")
        self._handle.flush()

    def write_frame(self, encoded_frame: bytes, direction: str = "rx",
                    timestamp_us: int | None = None) -> None:
        if timestamp_us is None:
            timestamp_us = int(time.time() * 1_000_000)
        record = {
            "t": timestamp_us,
            "dir": direction,
            "frame": base64.b64encode(encoded_frame).decode("ascii"),
        }
        self._handle.write(json.dumps(record, separators=(",", ":")) + "\n")
        self._handle.flush()

    def close(self) -> None:
        if not self._handle.closed:
            self._handle.close()

    def __enter__(self) -> "Recorder":
        return self

    def __exit__(self, *exc_info) -> None:
        self.close()


def read_dslog(path: str | os.PathLike[str]) -> Iterator[tuple[int, str, bytes]]:
    source = Path(path)
    with source.open("r", encoding="utf-8") as handle:
        first = handle.readline()
        if not first:
            raise ValueError("empty recording")
        header = json.loads(first)
        if header.get("format") != Recorder.FORMAT:
            raise ValueError("not an AeroDepth recording")
        if header.get("version") != Recorder.VERSION:
            raise ValueError(f"unsupported recording version {header.get('version')}")
        for line_number, line in enumerate(handle, start=2):
            line = line.strip()
            if not line:
                continue
            record = json.loads(line)
            try:
                frame = base64.b64decode(record["frame"], validate=True)
            except (KeyError, ValueError) as exc:
                raise ValueError(f"bad frame at line {line_number}") from exc
            yield int(record.get("t", 0)), str(record.get("dir", "rx")), frame


class ReplayTransport:
    """Transport that replays a .dslog recording at its original pace."""

    def __init__(self, path: str | os.PathLike[str], speed: float = 1.0) -> None:
        self.path = Path(path)
        self.speed = max(0.0, float(speed))
        self.name = f"replay:{self.path.name}"
        self._frames: list[tuple[int, bytes]] = []
        self._index = 0
        self._start_wall = 0.0
        self._start_log = 0
        self.finished = False
        for timestamp_us, direction, frame in read_dslog(self.path):
            if direction == "rx":
                self._frames.append((timestamp_us, frame))

    def open(self) -> None:
        self._index = 0
        self._start_wall = time.monotonic()
        self._start_log = self._frames[0][0] if self._frames else 0
        self.finished = False

    def close(self) -> None:
        pass

    def read(self, timeout: float = 0.2) -> bytes:
        if self._index >= len(self._frames):
            self.finished = True
            time.sleep(min(timeout, 0.05))
            return b""
        timestamp_us, frame = self._frames[self._index]
        if self.speed > 0.0:
            target = self._start_wall + (timestamp_us - self._start_log) / 1e6 / self.speed
            delay = target - time.monotonic()
            if delay > 0.0:
                time.sleep(min(delay, timeout))
                if delay > timeout:
                    return b""
        self._index += 1
        return frame

    def write(self, data: bytes) -> None:
        pass
