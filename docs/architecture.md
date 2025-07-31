# Architecture

## 1. Design goals

| Goal | Consequence |
|---|---|
| Sub-centimetre depth resolution, centimetre-level accuracy | 24-bit pressure sensing on both water and air ports, temperature compensation, careful time-stamping |
| Usable from a small multirotor | Payload under 1.1 kg, 12 V supply, single UART to the DJI bridge, one RF link |
| Operable without custom flight-controller firmware | Standard DJI MSDK/PSDK telemetry link; all mission logic lives on the payload |
| Recoverable data | Local ring buffer, ground-station recording, sequence numbers and command ACKs |
| Testable without hardware | Every non-hardware module compiles on a PC; a protocol-compatible simulator replaces sensors and radio |

## 2. Context

```mermaid
flowchart TB
    subgraph Air
        FC[DJI flight controller]
        BR[DJI MSDK bridge<br/>Android / PSDK adapter]
        RV[RV1103 payload computer]
        WS[Water sensor<br/>MS5837-30BA]
        AS[Air sensor<br/>MS5837-30BA]
        GN[ZED-F9P RTK]
        WC[Winch + encoder]
        RF[SX1262]
        FC <--> BR
        BR <-->|UART 460800<br/>DJI bridge protocol| RV
        WS -->|I2C 0x76| RV
        AS -->|I2C 0x77| RV
        GN -->|UART 115200<br/>NMEA + PPS| RV
        RV -->|PWM + direction| WC
        WC -->|quadrature| RV
        RV <-->|SPI/UART| RF
    end
    RF <-->|868 MHz AeroLink| GND[Ground station<br/>PyQt6]
```

The RV1103 runs a minimal Buildroot Linux image. The payload application is a
single-threaded, 50 Hz control loop; sensor conversion and telemetry encoding are
synchronous and bounded, which keeps worst-case latency predictable. A watchdog
thread (target build only) kicks a hardware watchdog and raises a fault if the main
loop stalls for more than 500 ms.

## 3. Data path

```mermaid
sequenceDiagram
    participant S as Pressure sensors
    participant D as depth_service
    participant P as depth_pipeline
    participant M as mission FSM
    participant T as telemetry
    participant R as radio / GS

    loop 20 Hz
        S->>D: water mbar, air mbar, temperature
        D->>D: gauge pressure, density, timestamp
        D->>P: raw depth + dt
        P->>P: calibration -> median -> Kalman
        P-->>D: depth, velocity, quality, stable
        D->>M: stable / line length / battery
        M->>T: state, events
        D->>T: depth sample (5 Hz)
        T->>R: DEPTH frame
    end
```

### 3.1 Time base

- `CLOCK_MONOTONIC` drives all control timing and filter `dt`.
- The ZED-F9P PPS output is captured by a GPIO timestamp. The application maintains
  `epoch_offset_us`; every telemetry sample is stamped with
  `monotonic_us + epoch_offset_us`.
- The DJI bridge supplies flight-controller timestamps. A minimum-RTT estimator
  tracks the offset between the DJI clock and the payload clock; the offset is used
  only for post-flight alignment, never for control.
- Sequence numbers, not timestamps, drive ACK/retry logic.

### 3.2 Depth computation

```
p_gauge_pa = (p_water_mbar - p_air_mbar) * 100
rho        = rho_freshwater(T) + 0.8 * salinity_ppt
d_raw      = p_gauge_pa / (rho * g)
d_cal      = c0 + c1*p_kpa + c2*(T - T_ref) + c3*p_kpa*(T - T_ref)
d_out      = Kalman(median(d_cal))
```

`d_raw` is retained in telemetry for diagnostics. The four calibration coefficients
are fitted on the PC from cast data; the payload only evaluates the polynomial.
Details are in [calibration.md](calibration.md).

### 3.3 Filtering

1. **Median filter, 5 samples.** Removes single-sample impulses from wave slap,
   aeration and I2C glitches without smearing the descent profile.
2. **Gated Kalman filter.** Two states (`depth`, `vertical velocity`), constant
   velocity model, acceleration spectral density `q = 0.02 m²/s³`. A measurement is
   accepted when `|innovation| < 4 sqrt(S)`; after five consecutive rejections the
   filter re-initialises from the measurement. Joseph-form covariance update keeps
   the matrix symmetric.
3. **Stability detector.** Depth is declared stable when `|v| < 0.05 m/s` and the
   standard deviation of the last second of raw depth is below 0.015 m. The mission
   FSM requires 2 s of continuous stability before it starts the measurement window.

### 3.4 Mission control

The FSM is deliberately independent from the winch and sensors:

```
IDLE -> ARMED -> DEPLOYING -> SETTLING -> MEASURING -> RETRACTING -> COMPLETE
  ^                  |            |            |             |
  +------------------+------------+------------+-------------+--> FAULT
```

Inputs are plain values (`line_m`, `depth_stable`, `fault_flags`, `battery_mv`), so
every transition is unit-tested. A winch stall, a settle/measure timeout, a sensor
fault or low battery forces `FAULT`; `STOP` or `ABORT` commands move directly to
`RETRACTING`.

## 4. Software layering

```mermaid
flowchart TB
    APP[main / mission / depth_service]
    PROTO[telemetry / dji_link / nmea]
    ALGO[depth_model / median / kalman / calibration]
    HAL[platform interface]
    HW[RV1103 Linux / host simulator]
    APP --> PROTO
    APP --> ALGO
    APP --> HAL
    PROTO --> ALGO
    HAL --> HW
```

- `algorithms/` has no OS dependency and no heap allocation.
- `firmware/` owns the 50 Hz loop, drivers and persistence.
- `groundstation/` is an independent Python implementation of the same protocol;
  there is no shared generated code, so a protocol change requires updating both
  sides and both test suites (intentional cross-checking).

## 5. Resource budget

| Resource | Budget | Notes |
|---|---|---|
| RAM (payload app) | < 8 MB | 512-byte frame buffers, 256-sample ring, no malloc after init |
| Flash | < 4 MB | Buildroot + app; algorithms ≈ 18 kB text |
| CPU | < 12 % of one A7 | 20 Hz filtering is negligible; Qt runs on the ground |
| Link airtime | < 25 % at 5 Hz | Depth 34 B, GNSS 40 B, status 28 B, ACKs |
| Payload power | 4.2 W typical | RV1103 1.1 W, radio 0.9 W (22 dBm), sensors 0.1 W, winch idle |

## 6. Failure handling

| Failure | Detection | Response |
|---|---|---|
| Pressure sensor NACK | 3 consecutive I2C errors | `FAULT_SENSOR`, stop winch, retract |
| Air port blocked | Differential pressure implausible at surface | reject zero calibration, warn operator |
| Winch stall | commanded motion, encoder delta < 1 cm for 1 s, current > 3 A | stop PWM, `FAULT_WINCH_STALL`, retract |
| RF loss | no heartbeat/ACK for 3 s | continue mission autonomously, buffer 60 s, retract after measure |
| RTK degradation | fix type < RTK float | keep depth valid, mark position quality, warn |
| Main-loop stall | watchdog | reset payload; winch driver has hardware timeout |
| Low battery | pack voltage < 21.0 V (6S) | abort after reaching surface, `FAULT_LOW_BATTERY` |

The radio-loss behaviour is intentionally conservative: the payload finishes the
current cast and retracts rather than hovering indefinitely.

## 7. Repository conventions

- C11, no compiler extensions in portable code; `-Werror -pedantic` in CI.
- SI units internally: metres, pascals, seconds, degrees Celsius.
- Wire protocol is little-endian; floats are IEEE-754 binary32.
- Public headers are self-contained and include what they use.
- Python targets 3.10+; Qt is optional for all tests.
