# AeroLink Protocol Specification

Version 1.0 — frozen 2025-03-18.

AeroLink is the byte-oriented protocol between the UAV payload and the ground
station. It is transport-agnostic: the same frames run over the 868 MHz radio, a
USB serial dongle, or TCP in the simulator.

## 1. Layering

```
application messages   DEPTH / GNSS / STATUS / COMMAND / ...
frame                  header + payload + CRC-16
byte stuffing          COBS, 0x00 delimiter
transport              SX1262 GFSK, UART, TCP
```

A receiver synchronises on `0x00`. Every frame is COBS-encoded, so the delimiter
never appears inside a frame. A corrupted frame is discarded at the CRC check and
the decoder immediately hunts for the next delimiter; no length field is trusted
before validation.

## 2. Frame format

After COBS decoding:

| Offset | Size | Field | Value / notes |
|---:|---:|---|---|
| 0 | 2 | magic | `0xA5 0x5A` |
| 2 | 1 | version | `0x01` |
| 3 | 1 | type | see §4 |
| 4 | 1 | flags | see §3 |
| 5 | 2 | sequence | little-endian, per-type counter, wraps at 65536 |
| 7 | 2 | payload length | little-endian, 0–512 |
| 9 | N | payload | type-specific |
| 9+N | 2 | CRC-16 | little-endian, CCITT-FALSE over bytes 0…8+N |

- CRC-16/CCITT-FALSE: polynomial `0x1021`, init `0xFFFF`, no reflection, no final
  XOR. Check value for `"123456789"` is `0x29B1`.
- Maximum raw frame: 9 + 512 + 2 = 523 bytes.
- Maximum encoded frame: 526 bytes, plus the `0x00` delimiter.
- All multi-byte integers are little-endian. `f32` is IEEE-754 binary32, `f64` is
  binary64. There is no implicit struct padding on the wire.
- Unknown types with a valid CRC are counted and ignored (forward compatibility).
- Reserved fields must be transmitted as zero and ignored on reception.

## 3. Flags

| Bit | Name | Meaning |
|---:|---|---|
| 0 | `ACK_REQUIRED` | Receiver must answer with an `ACK` frame |
| 1 | `RETRANSMIT` | This is a retry of an earlier frame |
| 2 | `PRIORITY` | May bypass the telemetry queue (commands, events) |
| 3 | `SIMULATED` | Originated by the payload simulator |
| 4–7 | reserved | zero |

## 4. Message types

| Type | Name | Direction | Payload |
|---:|---|---|---:|
| `0x01` | HELLO | payload → GS | 12 |
| `0x02` | HEARTBEAT | payload → GS | 9 |
| `0x03` | DEPTH | payload → GS | 34 |
| `0x04` | GNSS | payload → GS | 40 |
| `0x05` | STATUS | payload → GS | 28 |
| `0x06` | EVENT | payload → GS | 16 |
| `0x10` | COMMAND | GS → payload | 9 |
| `0x11` | ACK | both | 4 |
| `0x12` | CONFIG | both | 6 |
| `0x13` | CONFIG_ACK | both | 8 |
| `0x20` | LOG | payload → GS | 8…512 |
| `0x21` | RTCM | GS → payload | 6…512 |

### 4.1 HELLO (0x01)

| Offset | Type | Field |
|---:|---|---|
| 0 | u16 | firmware version, `major<<8 | minor` |
| 2 | u16 | build number |
| 4 | u32 | device id (chip serial hash) |
| 8 | u32 | capability bits: bit0 pressure, bit1 RTK, bit2 winch, bit3 DJI, bit4 RTCM |

### 4.2 HEARTBEAT (0x02)

| Offset | Type | Field |
|---:|---|---|
| 0 | u32 | uptime, ms |
| 4 | u8 | mission state (§6) |
| 5 | u16 | battery, mV |
| 7 | i8 | radio RSSI, dBm |
| 8 | u8 | reserved |

### 4.3 DEPTH (0x03)

| Offset | Type | Field |
|---:|---|---|
| 0 | u64 | UTC timestamp, µs since Unix epoch |
| 8 | f32 | filtered depth, m |
| 12 | f32 | raw calibrated depth before filtering, m |
| 16 | f32 | water absolute pressure, mbar |
| 20 | f32 | air reference pressure, mbar |
| 24 | f32 | water temperature, °C |
| 28 | f32 | quality, 0…1 |
| 32 | u16 | depth flags (§5) |

### 4.4 GNSS (0x04)

| Offset | Type | Field |
|---:|---|---|
| 0 | u64 | UTC timestamp, µs |
| 8 | f64 | latitude, degrees (WGS-84) |
| 16 | f64 | longitude, degrees |
| 24 | f32 | altitude above MSL, m |
| 28 | f32 | horizontal accuracy, m (1σ) |
| 32 | f32 | vertical accuracy, m (1σ) |
| 36 | u8 | fix type (§5) |
| 37 | u8 | satellites used |
| 38 | u16 | reserved |

### 4.5 STATUS (0x05)

| Offset | Type | Field |
|---:|---|---|
| 0 | u32 | uptime, ms |
| 4 | u8 | mission state |
| 5 | u16 | battery, mV |
| 7 | i8 | RSSI, dBm |
| 8 | i8 | CPU temperature, °C |
| 9 | u32 | accepted depth samples |
| 13 | u32 | rejected samples |
| 17 | f32 | winch line out, m |
| 21 | u32 | error flags (§5) |
| 25 | u8[3] | reserved |

### 4.6 EVENT (0x06)

| Offset | Type | Field |
|---:|---|---|
| 0 | u64 | UTC timestamp, µs |
| 8 | u16 | event code (§6) |
| 10 | u8 | severity: 0 info, 1 warning, 2 error |
| 11 | u8 | reserved |
| 12 | f32 | event argument (e.g. depth, line length, error detail) |

### 4.7 COMMAND (0x10)

| Offset | Type | Field |
|---:|---|---|
| 0 | u8 | command id (§6) |
| 1 | f32 | argument 0 |
| 5 | f32 | argument 1 |

Commands set `ACK_REQUIRED` and carry a fresh sequence number. The receiver
executes at most once per sequence number and always answers:

### 4.8 ACK (0x11)

| Offset | Type | Field |
|---:|---|---|
| 0 | u16 | acknowledged sequence |
| 2 | u8 | result (0 ok, 1 unknown command, 2 invalid argument, 3 busy, 4 hardware fault) |
| 3 | u8 | reserved |

### 4.9 CONFIG (0x12) / CONFIG_ACK (0x13)

`CONFIG`: `u8 key`, `u8 reserved`, `f32 value`.
`CONFIG_ACK`: `u8 key`, `u8 result`, `u16 reserved`, `f32 value`.

| Key | Name | Unit | Range |
|---:|---|---|---|
| 1 | salinity | ppt | 0–40 |
| 2 | target line | m | 0.5–29.5 |
| 3 | measure time | s | 1–60 |
| 4 | settle time | s | 1–30 |
| 5 | stability threshold | m | 0.005–0.2 |
| 6 | low battery warning | mV | 18000–26000 |

### 4.10 LOG (0x20)

`u16 chunk_id`, `u16 total_size`, `u16 offset`, `u8 length`, `u8 reserved`, then
`length` bytes. Logs are best-effort and may be interleaved with telemetry.

### 4.11 RTCM (0x21)

`u16 fragment index`, `u16 fragment count`, `u8 length`, `u8 reserved`, then RTCM3
bytes. Corrections are not retransmitted by AeroLink; the ground station repeats
the current fragment set every 5 s. The payload forwards fragments to the F9P UART.

## 5. Enumerations

### Depth flags

| Bit | Name |
|---:|---|
| 0 | `STABLE` |
| 1 | `CALIBRATED` |
| 2 | `SENSOR_FAULT` |
| 3 | `OUTLIER_REJECTED` |
| 4 | `SIMULATED` |

### GNSS fix type

| Value | Meaning |
|---:|---|
| 0 | no fix |
| 1 | GPS / 3D |
| 2 | differential GPS |
| 3 | PPS / precise |
| 4 | RTK fixed |
| 5 | RTK float |

### Mission state

| Value | Name |
|---:|---|
| 0 | IDLE |
| 1 | ARMED |
| 2 | DEPLOYING |
| 3 | SETTLING |
| 4 | MEASURING |
| 5 | RETRACTING |
| 6 | COMPLETE |
| 7 | FAULT |
| 8 | CALIBRATING |

### Error flags

| Bit | Name |
|---:|---|
| 0 | water sensor |
| 1 | air sensor |
| 2 | winch stall |
| 3 | winch encoder |
| 4 | RTK degraded |
| 5 | radio |
| 6 | low battery |
| 7 | watchdog |
| 8 | calibration invalid |

### Event codes

| Code | Name | Severity |
|---:|---|---|
| 1 | mission started | info |
| 2 | deploy started | info |
| 3 | bottom reached | info |
| 4 | depth stable | info |
| 5 | measurement complete | info |
| 6 | retract started | info |
| 7 | mission complete | info |
| 8 | mission aborted | warning |
| 9 | winch stall | error |
| 10 | timeout | error |
| 11 | low battery | error |
| 12 | sensor fault | error |
| 13 | zero calibration done | info |
| 14 | link restored | info |

## 6. Commands

| ID | Name | arg0 | arg1 |
|---:|---|---|---|
| 1 | START_MISSION | target line, m (0 = configured) | measure time, s (0 = configured) |
| 2 | STOP_MISSION | – | – |
| 3 | DEPLOY | target line, m | – |
| 4 | RETRACT | – | – |
| 5 | ZERO_CALIBRATE | known depth, m (usually 0) | – |
| 6 | SET_SALINITY | ppt | – |
| 7 | REQUEST_STATUS | – | – |
| 8 | ABORT | – | – |
| 9 | CLEAR_FAULT | – | – |
| 10 | SET_TARGET_LINE | m | – |
| 11 | SET_MEASURE_TIME | s | – |
| 12 | SET_SETTLE_TIME | s | – |

`ABORT` stops the winch immediately and latches `FAULT`; `STOP` performs a
controlled retract. `CLEAR_FAULT` is only accepted from `FAULT` or `COMPLETE` and
returns the FSM to `IDLE`.

## 7. Reliability

### Sequence numbers

Each sender keeps a 16-bit counter **per message type**. Telemetry receivers
compute packet loss from gaps. A gap does not trigger retransmission: stale depth
samples are worthless. Commands are different.

### Command execution

1. Ground station sends `COMMAND` with `ACK_REQUIRED`, sequence `s`.
2. Payload checks `(source, type, s)` against the last accepted command. If it is a
   duplicate, the payload re-sends the previous ACK without re-executing.
3. Payload validates arguments, executes, and sends `ACK` with the result.
4. On timeout (250 ms) the ground station retransmits with the same sequence and
   `RETRANSMIT`; three retries, then the UI reports failure.
5. A command that arrives while the FSM is busy returns result 3 (`BUSY`) unless it
   is `STOP`, `ABORT` or `REQUEST_STATUS`.

The duplicate cache is one entry deep because only one command may be in flight.
This is sufficient for a single-operator link and avoids unbounded state.

### Link monitoring

The ground station considers the link down after 3 s without any valid frame. The
payload does the same using GS heartbeats/ACKs. On loss the payload completes the
current cast autonomously and retracts.

### COBS

Canonical COBS with a maximum overhead of `ceil(n/254)`. The encoder emits no zero
bytes. The decoder rejects a block that ends without a zero byte, a code byte of
zero, or output that would exceed the caller's buffer.

## 8. Throughput

At 62.5 kbps GFSK the useful payload rate is approximately 6.2 kB/s after
preamble, sync, CRC and radio turnaround. Nominal telemetry:

| Message | Raw frame | Rate | Bandwidth |
|---|---:|---:|---:|
| DEPTH | 45 B | 5 Hz | 225 B/s |
| GNSS | 51 B | 1 Hz | 51 B/s |
| STATUS | 39 B | 1 Hz | 39 B/s |
| HEARTBEAT | 20 B | 1 Hz | 20 B/s |
| Events/ACKs | ~20 B | < 0.2 Hz | ~4 B/s |
| **Total** | | | **~340 B/s (5.5 %)** |

The remaining airtime is available for RTCM corrections (typically 2–4 kB/s at
1 Hz) and retries.

## 9. Compatibility

- Version 1.x receivers must ignore unknown message types and reserved bits.
- Any change to a payload layout requires a major version bump.
- The C and Python implementations are tested against the same golden frames
  (`algorithms/tests/test_telemetry.c` and `groundstation/tests/test_protocol.py`).
  The golden vector is:

```
type=DEPTH flags=0x01 seq=0x1234
timestamp=1735689600000000 depth=12.345 raw=12.401
p_water=2224.0 p_air=1013.2 temp=17.25 quality=0.94 flags=0x0001
```

The complete encoded frame is generated by `make -C firmware golden` and checked
into both test suites.
