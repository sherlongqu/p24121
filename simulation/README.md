# Simulation

`generate_mission.py` produces a deterministic synthetic cast:

- 72 s total: 5 s surface hold, 20 s descent to 14.2 m, 30 s bottom hold, 15 s
  ascent, 2 s surface;
- 20 Hz pressure samples with wave, air-reference and sensor noise;
- one 3.5 m pressure spike to exercise the median filter;
- RTK fixes with 2 cm horizontal noise;
- AeroLink frames recorded to `data/sample_mission.dslog`.

```bash
python3 simulation/generate_mission.py
```

The C pipeline can be exercised on the pressure CSV:

```bash
make -C algorithms tools
algorithms/build/depth_replay data/sample_pressure.csv > /tmp/depth.csv
```

The generated data is synthetic and must not be presented as field data.
