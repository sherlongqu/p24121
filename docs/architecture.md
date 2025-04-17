# Architecture

## 1. Design goals

| Goal | Consequence |
|---|---|
| Sub-centimetre depth resolution, centimetre-level accuracy | 24-bit pressure sensing on both water and air ports, temperature compensation, careful time-stamping |
| Usable from a small multirotor | Payload under 900 g, 12 V supply, single UART to the DJI bridge, one RF link |
| Operable without custom flight-controller firmware | Standard DJI MSDK/PSDK telemetry link; all mission logic lives on the payload |
| Recoverable data | Local ring buffer, ground-station recording, sequence numbers and command ACKs |
| Testable without hardware | Every non-hardware module compiles on a PC; a protocol-compatible simulator replaces sensors and radio |

## 2. Context

```mermaid
flowchart TB
    subgraph Air
        FC[DJI flight controller]
        BR[DJI MSDK bridge<br/>Android / PSDK adapter]
        RV[RV1103 payload computer]
        WS[Water sensor<br/>MS5837-30BA]
        AS[Air sensor<br/>MS5837-30BA]
        GN[ZED-F9P RTK]
        WC[Winch + encoder]
        RF[SX1262]
        FC <--> BR
        BR <-->|UART 460800<br/>DJI bridge protocol| RV
        WS -->|I2C 0x76| RV
        AS -->|I2C 0x77| RV
        GN -->|UART 115200<br/>NMEA + PPS| RV
        RV -->|PWM + direction| WC
        WC -->|quadrature| RV
        RV <-->|SPI/UART| RF
    end
    RF <-->|868 MHz AeroLink| GND[Ground station<br/>PyQt6]
```

The RV1103 runs a minimal Buildroot Linux image. The payload application is a
single-threaded, 50 Hz control loop; sensor conversion and telemetry encoding are
synchronous and bounded, which keeps worst-case latency predictable. A watchdog
thread (target build only) kicks a hardware watchdog and raises a fault if the main
loop stalls for more than 500 ms.

