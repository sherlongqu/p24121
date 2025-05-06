"""Small geographic helpers used by the track view and exports."""

from __future__ import annotations

import math
from dataclasses import dataclass
from typing import Iterable, Sequence

EARTH_RADIUS_M = 6371008.8


def haversine_m(lat1: float, lon1: float, lat2: float, lon2: float) -> float:
    """Great-circle distance in metres."""
    phi1 = math.radians(lat1)
    phi2 = math.radians(lat2)
    dphi = math.radians(lat2 - lat1)
    dlambda = math.radians(lon2 - lon1)
    a = (math.sin(dphi / 2.0) ** 2
         + math.cos(phi1) * math.cos(phi2) * math.sin(dlambda / 2.0) ** 2)
    return 2.0 * EARTH_RADIUS_M * math.asin(min(1.0, math.sqrt(a)))


def track_length_m(points: Sequence[tuple[float, float]]) -> float:
    total = 0.0
    for (lat1, lon1), (lat2, lon2) in zip(points, points[1:]):
        total += haversine_m(lat1, lon1, lat2, lon2)
    return total


@dataclass
class LocalFrame:
    """Local east/north projection around an origin.

    Equirectangular projection is accurate to well under a centimetre over the
    few hundred metres covered by one mission.
    """

    latitude_deg: float
    longitude_deg: float

    @property
    def metres_per_degree_lat(self) -> float:
        return 111132.92 - 559.82 * math.cos(2 * math.radians(self.latitude_deg))

    @property
    def metres_per_degree_lon(self) -> float:
        return 111412.84 * math.cos(math.radians(self.latitude_deg))

    def to_local(self, latitude_deg: float, longitude_deg: float) -> tuple[float, float]:
        east = (longitude_deg - self.longitude_deg) * self.metres_per_degree_lon
        north = (latitude_deg - self.latitude_deg) * self.metres_per_degree_lat
        return east, north

    def from_local(self, east_m: float, north_m: float) -> tuple[float, float]:
        latitude = self.latitude_deg + north_m / self.metres_per_degree_lat
        longitude = self.longitude_deg + east_m / self.metres_per_degree_lon
        return latitude, longitude


def bottom_elevation_m(altitude_msl_m: float, depth_m: float) -> float:
    return altitude_msl_m - depth_m


def distance_between_tracks_m(
    track_a: Iterable[tuple[float, float]],
    track_b: Iterable[tuple[float, float]],
) -> float:
    """Sum of point-wise distances; useful for repeatability checks."""
    total = 0.0
    for (lat1, lon1), (lat2, lon2) in zip(track_a, track_b):
        total += haversine_m(lat1, lon1, lat2, lon2)
    return total
