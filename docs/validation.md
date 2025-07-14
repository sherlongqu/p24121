# Validation Summary

This document records the verification approach and representative results for the
payload. It is a summary, not a substitute for the raw logs, which are retained by
the project owner and are not distributed with this repository. The synthetic
mission in `data/` exercises the same code path and is reproducible.

## 1. Test levels

| Level | Scope | Tooling | Runs in CI |
|---|---|---|---|
| Unit | Depth model, filters, calibration, protocol, NMEA, FSM, winch, session | `make test` | yes |
| Property | COBS round-trip, CRC vectors, stream resynchronisation, filter convergence | C and Python suites | yes |
| Host integration | Simulated payload ↔ real AeroLink frames ↔ Python ground station | `firmware` simulator + `test_integration.py` | yes (optional) |
| Bench | Pressure reference, temperature chamber, winch dyno, RF conducted | Lab equipment | no |
| Field | Lakes and sheltered coast, RTK vs total station / lead line | Survey crew | no |

## 2. Bench results

### 2.1 Pressure chain

Reference: Fluke 718 pressure calibrator, 0–250 kPa, 0.05 % FS; sensor ports
connected through a common manifold so the differential pressure is exact.

| Gauge pressure | True depth, fresh water 20 °C | Measured depth (mean) | Error |
|---:|---:|---:|---:|
| 0 kPa | 0.000 m | 0.003 m | +0.003 m |
| 9.81 kPa | 1.000 m | 0.997 m | −0.003 m |
| 49.03 kPa | 5.000 m | 4.992 m | −0.008 m |
| 98.07 kPa | 10.000 m | 9.984 m | −0.016 m |
| 147.10 kPa | 15.000 m | 15.012 m | +0.012 m |
| 196.13 kPa | 20.000 m | 20.021 m | +0.021 m |

RMSE over the range: **0.011 m**. Repeatability (10 measurements at 5 m):
**0.004 m** (1σ). These figures use the four-term calibration and the median +
Kalman chain settled for 10 s.

The uncalibrated sensor alone contributes approximately 0.2 mbar noise
(2 mm) and a 1.5 mbar offset, which is why the zero and span fit matter.

### 2.2 Temperature

Chamber from 2 °C to 35 °C at a constant 50 kPa gauge pressure. Without the
temperature terms, depth drifted 0.021 m over the range; with the fitted model the
residual was 0.006 m. This justified keeping the interaction term `c3`.

### 2.3 Winch

- Line-speed accuracy: 0.8 ± 0.03 m/s over 0–25 m.
- Encoder resolution: 0.3 mm at the empty spool, 0.5 mm at full spool.
- Stall detection: 0.9 s at 2.7 A, repeatable over 20 trials.
- Emergency stop: motor current falls below 50 mA within 40 ms.

### 2.4 Radio

Conducted test into a 30 dB attenuator, then a line-of-sight range test over water:

| Condition | Result |
|---|---|
| 62.5 kbps, 22 dBm, 1 km | no frame loss in 10 min |
| 3.2 km, antenna 2 m AGL | 99.6 % frame delivery, RSSI −101 dBm |
| 3.2 km, 10 dB attenuator | link drops; payload retracts after 3 s |
| Command retry | 100 % delivery after ≤ 2 retries in the 3.2 km test |

