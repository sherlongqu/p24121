# Field Operations Guide

## 1. Before leaving the lab

- [ ] Firmware and ground-station versions match (`HELLO` capabilities and
      `git describe`).
- [ ] Both pressure sensors read within 0.5 mbar of each other with the sonde dry
      and the air port open.
- [ ] Surface zero completed; `ZERO_CALIBRATE` returns result 0.
- [ ] Winch pays out and retracts smoothly through the full 30 m; encoder counts
      both directions; stall detection tested by gently restraining the spool.
- [ ] RTK fixed solution achieved on the base and rover; horizontal accuracy
      < 0.03 m; PPS present.
- [ ] Radio link tested at 100 m with the antenna connected; RSSI > −85 dBm.
- [ ] Ground station records a 60 s test log and exports CSV and GeoJSON.
- [ ] Battery packs charged; payload voltage > 24.5 V; winch fuse present.
- [ ] Tether inspected for cuts, abrasion and salt crystals; sonde membrane clean.

## 2. Site setup

1. Place the RTK base on a surveyed or averaged mark with a clear sky view. Let it
   average for at least 5 minutes.
2. Connect the base to the ground station (USB or network) and confirm RTCM
   corrections are flowing.
3. Erect the ground-station antenna 2 m above ground, away from metal.
4. Record the site name, water body, salinity (or conductivity), wind and wave
   conditions in the mission notes.
5. Measure the air pressure and water surface temperature at the launch point.

