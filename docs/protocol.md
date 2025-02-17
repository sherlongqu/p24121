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

