# Validation Summary

This document records the verification approach and representative results for the
payload. It is a summary, not a substitute for the raw logs, which are retained by
the project owner and are not distributed with this repository. The synthetic
mission in `data/` exercises the same code path and is reproducible.

## 1. Test levels

| Level | Scope | Tooling | Runs in CI |
|---|---|---|---|
| Unit | Depth model, filters, calibration, protocol, NMEA, FSM, winch, session | `make test` | yes |
| Property | COBS round-trip, CRC vectors, stream resynchronisation, filter convergence | C and Python suites | yes |
| Host integration | Simulated payload ↔ real AeroLink frames ↔ Python ground station | `firmware` simulator + `test_integration.py` | yes (optional) |
| Bench | Pressure reference, temperature chamber, winch dyno, RF conducted | Lab equipment | no |
| Field | Lakes and sheltered coast, RTK vs total station / lead line | Survey crew | no |

