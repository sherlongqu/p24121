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

