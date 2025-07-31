# Payload configuration

`calibration.json` is the reference copy of the depth calibration. The payload
uses the coefficients in `include/calibration_default.h` so a build cannot start
with an unverified runtime file. `scripts/fit_calibration.py` writes the JSON;
copy the four fitted coefficients into the header before building.

To apply a new calibration:

```bash
python3 scripts/fit_calibration.py cast.csv --out firmware/config/calibration.json
# update the four FW_CAL_* values in include/calibration_default.h
make -C firmware test sim
```

The JSON file is documentation and an input to the ground-station calibration
view; it is not parsed at boot.
