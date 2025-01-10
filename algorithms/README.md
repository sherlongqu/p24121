# Portable depth algorithms

C11 modules used by both the payload firmware and the PC test suite. No dynamic
memory, no OS calls, no floating-point assumptions beyond IEEE-754.

| Module | Purpose |
|---|---|
| `depth_model` | UNESCO density, hydrostatic pressure, four-term compensation |
| `median_filter` | Fixed-window spike rejection |
| `kalman` | Two-state depth/velocity filter with gating and re-acquisition |
| `ring_buffer` | Fixed-size history and statistics |
| `calibration` | Normal-equation least-squares fit |
| `depth_pipeline` | Calibration → median → Kalman → stability/quality |

```bash
make test        # 1100+ assertions
make sanitize    # UBSan, traps undefined behaviour
make tools       # build depth_replay
algorithms/build/depth_replay ../data/sample_pressure.csv
```

`depth_pipeline_push()` is the single entry point used by the firmware. The
pipeline keeps negative (above-surface) depth internally so surface waves do not
bias the estimate upward; `depth_output_t.depth_m` is clamped to zero for display.
