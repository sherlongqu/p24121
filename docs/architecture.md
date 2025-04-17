# Architecture

## 1. Design goals

| Goal | Consequence |
|---|---|
| Sub-centimetre depth resolution, centimetre-level accuracy | 24-bit pressure sensing on both water and air ports, temperature compensation, careful time-stamping |
| Usable from a small multirotor | Payload under 900 g, 12 V supply, single UART to the DJI bridge, one RF link |
| Operable without custom flight-controller firmware | Standard DJI MSDK/PSDK telemetry link; all mission logic lives on the payload |
| Recoverable data | Local ring buffer, ground-station recording, sequence numbers and command ACKs |
| Testable without hardware | Every non-hardware module compiles on a PC; a protocol-compatible simulator replaces sensors and radio |

