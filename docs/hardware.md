# Hardware

## 1. Bill of materials

| Ref | Part | Function | Key specification |
|---|---|---|---|
| U1 | Rockchip RV1103 | Payload computer | Cortex-A7 1.2 GHz + RISC-V, 64 MB DDR2, Linux |
| U2 | TE MS5837-30BA | Water pressure | 30 bar absolute, 24-bit ΔΣ, 0.2 mbar resolution, ±2 mbar |
| U3 | TE MS5837-30BA | Air reference | Same part, static port, common-mode rejection |
| U4 | u-blox ZED-F9P | RTK GNSS | Multi-band, 1 cm + 1 ppm horizontal, PPS |
| U5 | Semtech SX1262 | Radio | 868 MHz, GFSK 62.5 kbps, +22 dBm |
| U6 | DRV8874 + AS5600 | Winch driver / encoder | 3 A peak, 12-bit magnetic encoder |
| U7 | TPS54331 | 12 V → 5 V | 3 A buck |
| U8 | TLV75733 | 5 V → 3.3 V | 1 A LDO, low noise |
| J1 | USB-C | Service / debug | CDC-ACM console, firmware update |
| J2 | 4-pin M12 | RTK antenna | U.FL to SMA, 3.3 V bias |
| J3 | 2-pin M8 | Pressure sonde | Shielded, 1.5 m tether, IP68 |

## 2. Block diagram

```
            12 V pack
               |
        +------+------+
        |  TPS54331   |---- 5 V ---+---- RV1103
        +-------------+            |
                                   +---- SX1262 PA
                                   +---- ZED-F9P
                                   +---- TLV75733 -- 3.3 V -- sensors, encoder

  RV1103 --I2C1--> 0x76 water MS5837
         --I2C1--> 0x77 air MS5837
         --UART2--> ZED-F9P (NMEA, 115200 8N1) + PPS on GPIO1_A2
         --UART3--> DJI MSDK bridge (460800 8N1)
         --SPI0---> SX1262 (BUSY, DIO1, NSS, RESET)
         --PWM0---> DRV8874 IN1/IN2
         --GPIO---> encoder A/B (quadrature decoder in software)
```

## 3. Pressure ports

The water sensor is potted in a POM sonde with a stainless M5 port and a
hydrophobic PTFE membrane. The membrane passes pressure but blocks droplets and
silt; it adds < 0.2 mbar at the 20 Hz sampling rate and is characterised during
calibration. The sensor face is flush with the sonde body to avoid a stagnation
pocket.

The air sensor sits inside the avionics enclosure and is connected to a static port
on the underside of the payload, away from propeller wash. A 300 mm length of
3 mm ID tubing and a 10 cm³ damping volume form a first-order low-pass with a
corner near 1.6 Hz. This attenuates rotor pressure pulses without delaying the
common-mode reference significantly.

```
water:   [water] -> membrane -> MS5837-30BA -> tether -> I2C
air:     [static port] -> 3 mm tube -> 10 cm3 volume -> MS5837-30BA
```

Do **not** seal the air sensor in the same cavity as the water sonde: the reference
must see ambient static pressure. Both sensors are read back-to-back so that a
pressure transient affects both samples within 2 ms.

## 4. Winch and tether

- 30 m braided Dyneema tether, 1.2 mm, 45 kg breaking load, with a 2-conductor
  power/data pair and a strain member.
- Spool diameter 38 mm, 12-bit encoder on the spool shaft; line length is computed
  from encoder counts with a spool-fill compensation table.
- Target line speed 0.8 m/s; acceleration limit 1.5 m/s²; software current limit 2.5 A.
- The sonde is slightly buoyant (30 g) so it descends tail-first and the pressure
  port stays clear.
- A magnetic slip clutch protects the tether if the sonde snags.

Line length is **not** used as the depth measurement. It is used only for winch
control, stall detection and tether-tilt diagnostics. Depth always comes from the
pressure sensor, so boat motion, tether stretch and spool geometry do not bias the
result.

## 5. GNSS and time

The ZED-F9P is configured for 5 Hz `GGA` + `RMC` + `GSA` on UART2 and a 1 Hz PPS
pulse. The RTK base station is a second F9P with a surveyed mark, connected to the
ground station. Correction data are carried over the same AeroLink radio as RTCM3
frames (type `0x20`), or over the ground station's network when available.

- Horizontal accuracy: 0.01 m + 1 ppm (RTK fixed).
- Vertical accuracy: 0.015 m + 1 ppm. Vertical position is used for bottom
  elevation, not for depth.
- Antenna offset from the sonde exit point is measured once (lever arm) and applied
  in post-processing; during a cast the UAV holds position, so the offset is nearly
  constant.
- PPS is level-shifted to 3.3 V and captured on a GPIO edge; the timestamp is
  converted to UTC using the NMEA time-of-day. The design targets < 100 µs
  synchronisation to UTC, adequate for 20 Hz sampling.

## 6. Radio

- SX1262, 868.0 MHz, GFSK, 62.5 kbps, 22 dBm conducted.
- 50 Ω microstrip to an SMA connector; a 1/4-wave whip is used on the UAV and a
  5 dBi omni on the ground station.
- The radio module exposes a simple UART byte pipe. All framing, reliability and
  fragmentation live on the RV1103 and in the ground station, so the radio can be
  replaced without touching the protocol.
- Listen-before-talk with a 2 ms RSSI threshold and random 0–20 ms backoff; the
  link is half-duplex and command traffic has priority over telemetry.

## 7. Power

| Rail | Load | Typical | Peak |
|---|---|---|---|
| 12 V | winch | 0.2 A | 2.6 A |
| 5 V | RV1103 + radio | 0.55 A | 0.9 A |
| 3.3 V | sensors + GNSS | 0.18 A | 0.25 A |
| Total | | 4.2 W | 36 W (winch peak) |

A 6S 5 Ah pack powers the payload for approximately 4 h of surveying (without
winch peaks). The winch has a separate 12 V feed and a 5 A fuse. An INA219 monitors
pack voltage and current; low-voltage thresholds are configurable but default to
21.0 V warning and 20.4 V abort.

## 8. Mechanical and environmental

- Enclosure: 120 × 80 × 45 mm, ASA, IP65, with a Gore vent.
- Mass: 640 g payload + 210 g sonde + 180 g tether.
- Operating temperature: 0–45 °C; the pressure sensors are compensated to 0–40 °C.
- The sonde and tether are rated to 30 m. The 30 bar sensors cover the full
  range with margin; a pin-compatible 2 bar variant can be fitted for shallow
  work where the lower full-scale pressure gives slightly better noise. The
  firmware auto-detects the variant from the PROM and applies the matching
  compensation and scale.
- EMC: the radio and winch driver are on separate ground returns; the pressure
  sensor cable is shielded and the shield is tied at the enclosure end only.

## 9. Bring-up checklist

1. Verify 5 V and 3.3 V rails before inserting the RV1103 module.
2. Confirm `i2cdetect -y 1` shows `0x76` and `0x77`.
3. Check the ZED-F9P outputs GGA at 5 Hz and PPS at 1 Hz.
4. Confirm the winch encoder counts up when paying out and down when retracting.
5. Run a 30-minute link soak test at low power before the first flight.
6. Perform a dry cast over land with the sonde in a bucket of known depth.
7. Zero the depth offset at the surface and record the air pressure.
