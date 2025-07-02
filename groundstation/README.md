# AeroDepth Ground Station

PyQt6 mission-control and monitoring application for the AeroDepth payload.

## Install

```bash
python3 -m venv .venv
.venv/bin/pip install -e '.[gui]'
```

The core protocol, session and link modules do not import Qt or pyserial, so the
unit tests run without either dependency.

## Run

```bash
# Payload simulator (from the repository root)
make -C firmware run

# Ground station
PYTHONPATH=groundstation/src .venv/bin/python -m depthstation --tcp 127.0.0.1:4353

# Replay a recording
PYTHONPATH=groundstation/src .venv/bin/python -m depthstation \
    --replay data/sample_mission.dslog

# Serial radio dongle
PYTHONPATH=groundstation/src .venv/bin/python -m depthstation \
    --serial /dev/ttyUSB0 --baud 115200
```

The window has live depth and quality, a track map in local east/north metres, a
sounding table, an event log and mission summary. Live sessions are recorded to
`recordings/*.dslog`; CSV and GeoJSON are exported from the toolbar.

## Architecture

| Module | Responsibility |
|---|---|
| `protocol.py` | AeroLink COBS/CRC framing and typed payloads |
| `link.py` | TCP/serial transports, reader thread, command ACK/retry |
| `session.py` | Mission model, `.dslog` recorder/replay, CSV/GeoJSON export |
| `filter.py` | Offline median + Kalman reference implementation |
| `geo.py` | Local ENU projection and distance helpers |
| `ui/` | Qt widgets; imported only by `app.py` |

## Tests

```bash
make test
```
