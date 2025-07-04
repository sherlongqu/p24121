#!/usr/bin/env python3
"""Fit the four-term pressure/temperature depth model from cast data.

Input CSV columns (header required):
    pressure_kpa, temperature_c, depth_m

or the aliases:
    p_kpa, water_temp_c, reference_depth_m

Output is the JSON calibration document used by the payload and ground station.
The same normal-equation/Gaussian-elimination approach is implemented in
``algorithms/src/calibration.c``; this script is the offline companion.
"""

from __future__ import annotations

import argparse
import csv
import json
import math
from pathlib import Path

ALIASES = {
    "pressure_kpa": ("pressure_kpa", "p_kpa", "pressure"),
    "temperature_c": ("temperature_c", "water_temp_c", "temp_c", "temperature"),
    "depth_m": ("depth_m", "reference_depth_m", "depth"),
}


def read_samples(path: Path) -> list[tuple[float, float, float]]:
    with path.open(newline="", encoding="utf-8") as handle:
        reader = csv.DictReader(handle)
        if reader.fieldnames is None:
            raise ValueError("CSV has no header")
        columns = {}
        for canonical, names in ALIASES.items():
            for name in names:
                if name in reader.fieldnames:
                    columns[canonical] = name
                    break
            else:
                raise ValueError(f"missing column {canonical} (tried {names})")
        samples = []
        for row in reader:
            try:
                samples.append((
                    float(row[columns["pressure_kpa"]]),
                    float(row[columns["temperature_c"]]),
                    float(row[columns["depth_m"]]),
                ))
            except (TypeError, ValueError) as exc:
                raise ValueError(f"bad row: {row}") from exc
    if len(samples) < 5:
        raise ValueError("at least five samples are required")
    return samples


def solve(matrix: list[list[float]]) -> list[float]:
    n = len(matrix)
    for col in range(n):
        pivot = max(range(col, n), key=lambda row: abs(matrix[row][col]))
        if abs(matrix[pivot][col]) < 1e-12:
            raise ValueError("singular normal matrix")
        matrix[col], matrix[pivot] = matrix[pivot], matrix[col]
        for row in range(col + 1, n):
            factor = matrix[row][col] / matrix[col][col]
            for k in range(col, n + 1):
                matrix[row][k] -= factor * matrix[col][k]
    solution = [0.0] * n
    for row in range(n - 1, -1, -1):
        total = matrix[row][n] - sum(matrix[row][col] * solution[col]
                                    for col in range(row + 1, n))
        solution[row] = total / matrix[row][row]
    return solution


def fit(samples: list[tuple[float, float, float]], t_ref: float):
    def solve_terms(terms: int) -> list[float]:
        normal = [[0.0] * (terms + 1) for _ in range(terms)]
        for pressure, temperature, depth in samples:
            t = temperature - t_ref
            basis = [1.0, pressure, t, pressure * t][:terms]
            for row in range(terms):
                for col in range(terms):
                    normal[row][col] += basis[row] * basis[col]
                normal[row][terms] += basis[row] * depth
        return solve(normal)

    try:
        coefficients = solve_terms(4)
        terms = 4
    except ValueError:
        coefficients = solve_terms(3)
        terms = 3
    coefficients += [0.0] * (4 - len(coefficients))

    residuals = []
    for pressure, temperature, depth in samples:
        t = temperature - t_ref
        predicted = (coefficients[0] + coefficients[1] * pressure
                     + coefficients[2] * t + coefficients[3] * pressure * t)
        residuals.append(predicted - depth)
    mean = sum(depth for _, _, depth in samples) / len(samples)
    ss_tot = sum((depth - mean) ** 2 for _, _, depth in samples)
    ss_res = sum(error * error for error in residuals)
    return {
        "t_ref_c": t_ref,
        "c0": coefficients[0],
        "c1": coefficients[1],
        "c2": coefficients[2],
        "c3": coefficients[3],
        "interaction_disabled": terms == 3,
        "rmse_m": math.sqrt(ss_res / len(samples)),
        "max_error_m": max(abs(error) for error in residuals),
        "r2": 1.0 - ss_res / ss_tot if ss_tot > 1e-12 else 1.0,
        "samples": len(samples),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv", type=Path, help="cast CSV")
    parser.add_argument("--t-ref", type=float, default=20.0,
                        help="reference temperature in °C (default 20)")
    parser.add_argument("--out", type=Path, help="write JSON here")
    args = parser.parse_args()

    try:
        samples = read_samples(args.csv)
        result = fit(samples, args.t_ref)
    except ValueError as exc:
        parser.error(str(exc))
        return 2

    text = json.dumps(result, indent=2) + "\n"
    if args.out:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(text, encoding="utf-8")
        print(f"wrote {args.out}")
        print(f"rmse={result['rmse_m']:.4f} m  max={result['max_error_m']:.4f} m  "
              f"n={result['samples']}")
    else:
        print(text, end="")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
