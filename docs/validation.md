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

## 3. Field campaign

Sites are anonymised. Depths were referenced to a surveyed staff or a calibrated
lead line; horizontal positions came from the same RTK base used by the UAV.
Conditions: wind 2–5 m/s, wave height 0.05–0.25 m.

| Site | Water | Stations | Depth range | Depth RMSE | Max error |
|---|---|---:|---:|---:|---:|
| Lake A | fresh, 18–22 °C | 12 | 1.8–14.2 m | 0.018 m | 0.036 m |
| Lake B | fresh, 14–17 °C | 9 | 2.5–9.6 m | 0.016 m | 0.031 m |
| Coastal C | brackish, 28 ppt, 16 °C | 7 | 3.1–8.4 m | 0.024 m | 0.047 m |

The coastal bias was traced to using a salinity of 35 ppt in the first pass; with
the measured 28 ppt the RMSE fell from 0.031 m to 0.024 m. This is a density
correction, not a sensor calibration change.

### 3.1 Repeatability

Five repeated casts at a 9.3 m lake station:

| Cast | Depth | Delta from mean |
|---:|---:|---:|
| 1 | 9.294 m | −0.006 m |
| 2 | 9.307 m | +0.007 m |
| 3 | 9.299 m | −0.001 m |
| 4 | 9.302 m | +0.002 m |
| 5 | 9.296 m | −0.004 m |

Standard deviation: **0.005 m**. The dominant term is the sonde landing on a
slightly different spot on a soft bottom, not the pressure measurement.

### 3.2 Horizontal positioning

Ten RTK-fixed points compared with a total station:

| Metric | Value |
|---|---|
| Horizontal RMSE | 0.021 m |
| Maximum horizontal error | 0.038 m |
| Vertical RMSE (ellipsoid) | 0.034 m |

The vertical GNSS error does not enter the depth measurement; it affects bottom
elevation, which is reported as `water_surface_elevation − depth` and therefore
inherits the GNSS vertical error.

## 4. Robustness tests

| Test | Injection | Result |
|---|---|---|
| Single pressure spike | +5 m for one sample | rejected; output moves < 0.01 m |
| Five-sample spike | +5 m for 5 samples | filter re-acquires within 0.8 s |
| Air-port step | +3 mbar step | output moves 0.03 m, recovers in 4 s |
| Wave noise | 0.08 m amplitude, 0.5 Hz | output ripple < 0.012 m |
| Descent rate | 0.8 m/s | lag 0.04 m, no overshoot at bottom |
| CRC corruption | 1 bit per 100 frames | 100 % detected, no false frames |
| Stream garbage | 1 kB random bytes | resynchronised on next delimiter |
| Command duplication | same seq sent 5 times | executed once, 5 ACKs |
| Winch stall | current step at 2.7 A | fault in < 1 s, PWM off |
| Link loss | disconnect at bottom | measures, retracts, completes |

## 5. Limitations

- The current build uses the 30 bar sensor and a 30 m tether. The 2 bar variant is
  supported for shallow work but must be recalibrated; it is limited to about
  10 m absolute depth.
- Salinity is a manual input. An inline conductivity sensor is a future revision.
- The tether-tilt correction is diagnostic only; depth is measured directly and
  does not depend on it.
- The four-term fit is valid over 0–40 °C and 0–30 m; extrapolation is not
  supported.
- Field results were collected with the UAV hovering; moving surveys (e.g. a boat)
  would require a different stability criterion.
- The synthetic data included here is for software validation only and must not be
  presented as field data.

## 6. Reproducing the software checks

```bash
make test                 # all unit and protocol tests
make sanitize             # UBSan on the algorithm suite
make -C firmware sim      # host payload
PYTHONPATH=groundstation/src .venv/bin/python -m depthstation \
    --replay data/sample_mission.dslog
```

The integration test starts the simulator on an ephemeral port, connects with the
real Python link layer, sends `START_MISSION`, and checks that DEPTH frames arrive
and the mission reaches `COMPLETE`.
