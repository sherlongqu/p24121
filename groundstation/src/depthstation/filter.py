"""Offline reference implementation of the depth filters.

The payload runs the C implementation. This Python version is used for
post-processing in the ground station and as an executable cross-check of the
algorithm during development.
"""

from __future__ import annotations

import math
from collections import deque
from typing import Iterable, Sequence


def median_filter(values: Sequence[float], window: int = 5) -> list[float]:
    if window < 1:
        raise ValueError("window must be >= 1")
    output: list[float] = []
    history: deque[float] = deque(maxlen=window)
    for value in values:
        history.append(float(value))
        ordered = sorted(history)
        n = len(ordered)
        if n % 2:
            output.append(ordered[n // 2])
        else:
            output.append(0.5 * (ordered[n // 2 - 1] + ordered[n // 2]))
    return output


class DepthKalman:
    def __init__(self, depth0: float = 0.0, meas_r: float = 4e-4,
                 accel_q: float = 0.02, gate_sigma: float = 4.0,
                 max_rejects: int = 5) -> None:
        self.accel_q = accel_q
        self.meas_r = meas_r
        self.gate_sigma = gate_sigma
        self.max_rejects = max_rejects
        self.depth = float(depth0)
        self.velocity = 0.0
        self.p00 = meas_r
        self.p01 = 0.0
        self.p11 = 0.01
        self.reject_count = 0
        self.rejects = 0

    def predict(self, dt_s: float) -> None:
        dt = max(0.0, min(float(dt_s), 2.0))
        if dt <= 0.0:
            return
        self.depth += dt * self.velocity
        p00, p01, p11 = self.p00, self.p01, self.p11
        q = self.accel_q
        self.p00 = p00 + 2 * dt * p01 + dt * dt * p11 + q * dt ** 3 / 3.0
        self.p01 = p01 + dt * p11 + q * dt * dt / 2.0
        self.p11 = p11 + q * dt

    def update(self, measurement: float) -> int:
        if not math.isfinite(measurement):
            return 1
        s = self.p00 + self.meas_r
        if s <= 1e-12:
            self.reset(measurement)
            return 2
        innovation = measurement - self.depth
        if abs(innovation) > self.gate_sigma * math.sqrt(s):
            self.rejects += 1
            self.reject_count += 1
            if self.reject_count >= self.max_rejects:
                self.reset(measurement)
                return 2
            return 1
        self.reject_count = 0
        k0 = self.p00 / s
        k1 = self.p01 / s
        self.depth += k0 * innovation
        self.velocity += k1 * innovation
        p00, p01, p11 = self.p00, self.p01, self.p11
        r = self.meas_r
        self.p00 = (1 - k0) ** 2 * p00 + k0 ** 2 * r
        self.p01 = (1 - k0) * (p01 - k1 * p00) + k0 * k1 * r
        self.p11 = p11 - 2 * k1 * p01 + k1 ** 2 * p00 + k1 ** 2 * r
        return 0

    def reset(self, measurement: float) -> None:
        self.depth = measurement
        self.velocity = 0.0
        self.p00 = self.meas_r
        self.p01 = 0.0
        self.p11 = 0.01
        self.reject_count = 0


def smooth_depths(values: Iterable[float], window: int = 5,
                  dt_s: float = 0.05) -> list[float]:
    smoothed = median_filter(list(values), window)
    if not smoothed:
        return []
    kalman = DepthKalman(smoothed[0])
    output = []
    for value in smoothed:
        kalman.predict(dt_s)
        kalman.update(value)
        output.append(kalman.depth)
    return output
