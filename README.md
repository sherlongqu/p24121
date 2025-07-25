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

