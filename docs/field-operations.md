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

## 3. Pre-flight

| Step | Expected |
|---|---|
| Power payload, wait 30 s | HELLO + HEARTBEAT at 1 Hz |
| Ground station connect | link up, fix type 4, battery > 24 V |
| Sonde dry, zero | depth within ±0.02 m |
| Deploy 1 m over land, sonde in bucket | depth ≈ 1.00 m ± 0.02 m |
| Retract | line returns to < 0.2 m, no stall |
| Arm mission | state ARMED |
| Check propeller wash effect | air pressure variation < 0.5 mbar at hover |

If the air pressure varies more than 1 mbar at hover, move the static port or add
damping; do not launch.

## 4. Mission

1. Fly to the station and hold position at 8–15 m AGL. The sonde should be clear of
   the ground and rotor wash.
2. Confirm RTK fixed and depth near zero.
3. Press **Start mission**. The payload deploys to the configured line length
   (default 12 m) at 0.8 m/s.
4. Watch `DEPTH`, `STATUS` and the event log. Expected sequence:
   `mission started` → `deploy started` → `bottom reached` → `depth stable` →
   `measurement complete` → `retract started` → `mission complete`.
5. If the depth curve flattens before the target line, the sonde has reached the
   bottom. That is normal; the line target is a maximum, not a requirement.
6. On completion, confirm the sonde is fully retracted before moving to the next
   station.
7. Repeat at 10–30 m spacing. The ground station keeps every sample with its RTK
   position; no manual station numbering is required.

### Abort

| Situation | Action |
|---|---|
| Winch stall / tether snag | **Abort** (stops PWM, latches fault); do not fly away |
| Link loss | Payload finishes the cast and retracts autonomously; re-establish link |
| Wind > 8 m/s or waves > 0.4 m | Stop mission, retract, land |
| Low battery warning | Stop mission, retract, land immediately |
| Depth suddenly > 1 m deeper than expected | Stop, retract, inspect sonde and air port |

## 5. After the flight

- Retract, power down the winch, then the payload.
- Rinse the sonde and tether with fresh water; dry the pressure port; do not poke
  the membrane.
- Export the `.dslog`, CSV and GeoJSON from the ground station. Files are written
  with UTC timestamps in the name.
- Record the calibration check: sonde in a bucket of known depth before packing.
- Recharge and balance the packs; inspect the tether and spool.

## 6. Ground-station controls

| Control | Effect |
|---|---|
| Connect | Opens serial/TCP link and starts HELLO/heartbeat monitoring |
| Start mission | `START_MISSION` with target line and measure time |
| Stop | `STOP_MISSION`, controlled retract |
| Abort | `ABORT`, immediate stop + fault latch |
| Deploy / Retract | Manual winch jog (used for pre-flight checks) |
| Zero | `ZERO_CALIBRATE` at the current depth |
| Salinity | Sets density correction |
| Export | CSV (samples) and GeoJSON (track + soundings) |
| Replay | Loads a `.dslog` without hardware |

## 7. Troubleshooting

**No HELLO.** Check radio power, baud rate (115200), antenna, and that the payload
application is running. The simulator listens on TCP 4353.

**Frames arrive but CRC errors are high.** Reduce air rate to 38.4 kbps, check the
antenna VSWR, and keep the ground antenna away from the laptop and metal.

**Depth stays at zero.** The sonde is not submerged, the membrane is blocked, or
the gauge pressure is negative because the air reference is above water pressure
(e.g. sonde lifted out). Check raw pressure in the diagnostics panel.

**Depth is noisy at the surface.** Normal wave action. The median/Kalman output
should stay within ±0.03 m; if not, increase the median window in config.

**Winch stalls at the bottom.** The sonde may be embedded in soft sediment. Stop,
retract slowly; do not pay out more line. The pressure reading is still valid if
the sonde is stationary.

**Mission does not leave SETTLING.** Stability requires 2 s below 0.05 m/s. Check
tether motion and the stability threshold; the FSM times out after 15 s and raises
`FAULT_TIMEOUT`.
