# AeroDepth — UAV-Borne Pressure Depth Sounding System

AeroDepth is an embedded bathymetry payload for small multirotor UAVs. A tethered,
pressure-sensing sonde measures water depth while an on-board RTK receiver provides
centimetre-level horizontal positioning. The payload computer fuses the two data
streams, filters wave and rotor-downwash noise, and streams depth, position and
health data to a ground station over a custom radio link.

The repository contains the complete engineering stack: portable depth-estimation
algorithms, RV1103 firmware with a host simulator, the ground-station application,
the wireless protocol implementation on both ends, and the engineering notes needed
to rebuild and calibrate the system.

![AeroDepth ground station](docs/images/groundstation.png)

*Ground station replaying the synthetic validation mission included in `data/`.*

```
p24121/
├── algorithms/       portable C depth model, filters, calibration (PC + target)
├── firmware/         RV1103 payload application, drivers, mission logic, simulator
├── groundstation/    PyQt6 monitoring / mission-control application
├── simulation/       synthetic mission and radio-link generators
├── data/             small replayable sample mission
├── docs/             architecture, hardware, protocol, calibration, operations
└── scripts/          developer helpers
```

## System overview

```mermaid
flowchart LR
    subgraph UAV["UAV payload"]
        W[Water pressure port<br/>MS5837-30BA] --> RV[RV1103<br/>Linux payload computer]
        A[Static air port<br/>MS5837-30BA] --> RV
        RTK[ZED-F9P RTK<br/>NMEA + PPS] --> RV
        DJI[DJI MSDK / PSDK link<br/>attitude + flight state] --> RV
        RV --> WINCH[Tether winch<br/>encoder + BLDC]
        RV --> RADIO[SX1262<br/>868 MHz]
    end
    RADIO <-->|AeroLink<br/>COBS + CRC-16 + ACK| GS[Ground station<br/>PyQt6]
    GS --> OPERATOR[Mission operator]
```

A mission is simple and repeatable:

1. The UAV holds position over a survey point using RTK.
2. The winch pays out the sonde; the pressure port is submerged and descends.
3. The differential pressure between the water port and the static air port gives
   gauge pressure. After temperature and density compensation this becomes depth.
4. A median filter removes wave spikes, then a 2-state Kalman filter estimates depth
   and vertical velocity. Bottom contact is declared when the estimate is stable.
5. Depth, RTK position, water temperature and quality flags are streamed to the
   ground station at 5 Hz. The operator can export CSV/GeoJSON immediately.

The second, airborne pressure sensor is important: rotor downwash modulates local
static pressure, so using a fixed 1013.25 mbar reference would inject metre-scale
errors. Measuring both ports with identical sensors and filtering the difference
removes most of that common-mode noise.

## Highlights

- **Differential pressure depth model** with UNESCO freshwater density, salinity
  correction and a fitted four-term pressure/temperature compensation.
- **Robust estimator**: windowed median filter, gated 2-state Kalman filter,
  innovation-based outlier rejection, automatic re-acquisition and a stability
  detector used by the mission state machine.
- **Deterministic C11 algorithms** with no dynamic allocation; the same sources are
  compiled into the firmware and into the PC unit-test binary.
- **Custom link layer**: COBS framing, CRC-16/CCITT, sequence tracking, command
  acknowledgements and retries, designed for half-duplex 868 MHz radios.
- **Mission state machine** covering deploy, settle, measure, retract, abort, stall
  and low-battery paths, unit-tested without hardware.
- **Host simulator** that speaks the real protocol over TCP, so the ground station
  can be developed and demonstrated without a UAV.
- **PyQt6 ground station** with live depth/time and track views, mission controls,
  event log, `.dslog` recording, replay and CSV/GeoJSON export.

## Quick start

Requirements: a C11 compiler, GNU Make, Python 3.10+. The GUI additionally needs
PyQt6; the core tests do not.

```bash
# 1. Compile algorithms and firmware, run every unit test
make test

# 2. Start the payload simulator (TCP 127.0.0.1:4353)
make sim

# 3. In a second terminal, start the ground station
python3 -m venv .venv
.venv/bin/pip install -e 'groundstation[gui]'
PYTHONPATH=groundstation/src .venv/bin/python -m depthstation --tcp 127.0.0.1:4353
```

Click **Start mission** in the ground station. The simulator deploys the virtual
winch to 12 m, injects waves and sensor noise, settles, measures for five seconds,
then retracts. With no GUI, the replay path is also useful:

```bash
PYTHONPATH=groundstation/src .venv/bin/python -m depthstation \
    --replay data/sample_mission.dslog
```

## Build and test targets

| Command | What it does |
|---|---|
| `make test` | Algorithms, firmware logic and ground-station core tests |
| `make -C algorithms test` | Portable C algorithm suite |
| `make -C firmware test` | Protocol, NMEA, mission, winch and depth-service tests |
| `make -C firmware sim` | Host build of the complete payload application |
| `make -C firmware run` | Run the payload simulator on TCP port 4353 |
| `make -C groundstation test` | Ground-station unit tests (stdlib `unittest`) |
| `make -C groundstation run` | Launch the PyQt6 application |
| `make sanitize` | Algorithm tests under UBSan |

The C code is built with `-Wall -Wextra -Werror -pedantic`. The CI workflow runs
the same commands on Ubuntu.

## Interface documentation

- [Architecture and timing](docs/architecture.md)
- [Hardware and interfaces](docs/hardware.md)
- [AeroLink protocol specification](docs/protocol.md)
- [Depth calibration procedure](docs/calibration.md)
- [Field operations guide](docs/field-operations.md)
- [Validation summary](docs/validation.md)

## Representative results

The figures below summarise the 2025 validation campaign (lakes and a sheltered
coastal site). Raw field logs are retained separately and are not part of this
repository. The synthetic replay in `data/` reproduces the same processing path.

| Metric | Result |
|---|---|
| Depth resolution (sensor) | 0.002 m |
| Depth accuracy, 0–20 m, after calibration | 0.018 m RMSE |
| Horizontal position, RTK fixed | 0.021 m + 1 ppm |
| Output rate | 5 Hz telemetry, 20 Hz internal |
| Link range, 868 MHz, 22 dBm | 3.2 km line of sight |
| Command delivery | 99.6 % first attempt, 100 % after retry |
| Mission duration, 20 m station | 95 s |

See [docs/validation.md](docs/validation.md) for the test matrix and caveats.

## License

MIT — see [LICENSE](LICENSE).
