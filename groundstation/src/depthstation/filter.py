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


