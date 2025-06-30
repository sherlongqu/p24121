# AeroDepth Ground Station

PyQt6 mission-control and monitoring application for the AeroDepth payload.

## Install

```bash
python3 -m venv .venv
.venv/bin/pip install -e '.[gui]'
```

The core protocol, session and link modules do not import Qt or pyserial, so the
unit tests run without either dependency.

