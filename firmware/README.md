# RV1103 payload firmware

Single-threaded 50 Hz payload application with a protocol-compatible host
simulator.

```bash
make test          # protocol, NMEA, DJI, MS5837, winch, mission, depth service
make sim           # build build/aerodepth-sim
make run           # run the simulator on 127.0.0.1:4353
make target-check  # compile the RV1103 platform stubs
make golden        # print the AeroLink golden frame
```

The simulator accepts `--auto` (start a 12 m cast when the ground station
connects) and `--duration N` (exit after N seconds). The TCP port is read from
`AERODEPTH_PORT`, default 4353.

## Layers

| Path | Contents |
|---|---|
| `src/app.c` | control loop, command handling, telemetry scheduling |
| `src/depth_service.c` | sensor sample → pipeline → wire sample |
| `src/mission.c` | deploy/settle/measure/retract FSM |
| `src/winch.c` | position PID, anti-windup, stall detection |
| `src/telemetry.c` | COBS, CRC-16, frame and payload codecs |
| `src/nmea.c` | GGA/RMC parsing |
| `src/dji_link.c` | DJI bridge framing, state, time sync |
| `src/ms5837.c` | pressure/temperature compensation (02BA and 30BA) |
| `src/platform_host.c` | virtual winch/sensors + TCP radio |
| `src/platform_rv1103.c` | target integration stubs (fail closed) |

## Target integration

`platform.h` is the only hardware boundary. Implement these calls in
`platform_rv1103.c`:

- `platform_i2c_transfer()` — `/dev/i2c-1`, addresses `0x76` (water) and `0x77`
  (air);
- `platform_sensor_read()` — read both MS5837s and return mbar/°C;
- `platform_winch_*()` — PWM sysfs and quadrature encoder;
- `platform_link_*()` — SX1262 byte pipe over UART;
- `platform_epoch_us()` — PPS-disciplined UTC.

The checked-in stubs return failures or zero motion. This is deliberate: an
accidental target build cannot command the winch or transmit.

## Timing

- 20 Hz pressure sampling, 5 Hz DEPTH, 1 Hz GNSS/STATUS/HEARTBEAT.
- Commands are ACKed and de-duplicated by sequence number.
- Mission timers use `CLOCK_MONOTONIC`; telemetry timestamps use the UTC epoch.
