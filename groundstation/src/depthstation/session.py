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


