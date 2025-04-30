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

