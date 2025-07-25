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

