# Depth Calibration

## 1. Why calibrate

The pressure sensor is accurate, but the complete chain has systematic terms that
do not cancel:

- sensor offset and span tolerance,
- membrane and port geometry,
- the static air reference's pneumatic lag,
- water density differing from the nominal 1000 kg/m³,
- small temperature-dependent gain and offset,
- tether angle and sonde immersion depth (from the surface to the pressure port).

A four-term model removes the first-order terms and the pressure/temperature
interaction. It is fitted offline and evaluated on the payload in a few
multiplications.

## 2. Model

Let

```
p_kpa = (p_water_mbar - p_air_mbar) / 10
t     = T_water_C - T_ref
```

where `T_ref` is the calibration reference temperature (20 °C by default). The
calibrated depth is

```
d = c0 + c1*p_kpa + c2*t + c3*p_kpa*t
```

`c0` is the surface offset, `c1` the pressure-to-depth scale, `c2` the temperature
offset and `c3` the interaction. Setting `c3 = 0` gives the simple linear
pressure–depth compensation; the full model is used when casts cover a temperature
range wider than 3 °C.

The density conversion used to produce the raw diagnostic depth is

```
rho(T, S) = rho_fresh(T) + 0.8*S
rho_fresh(T) = 1000 * (1 - ((T + 288.9414) / (508929.2*(T + 68.12963))) * (T - 3.9863)^2)
```

This is the standard freshwater approximation; the salinity term is linear and is
adequate over the 0–35 ppt range (error < 0.3 %). For brackish water, enter the
measured salinity; for seawater use 35 ppt. The calibration fit itself is in
pressure space, so a density error mostly affects the diagnostic `raw_depth_m`, not
the fitted depth.

## 3. Fitting

Given `N ≥ 5` samples `(p_i, t_i, d_i)` where `d_i` is the reference depth:

```
X = [1, p_i, t_i, p_i*t_i]
c = (X^T X)^-1 X^T d
```

The implementation builds the 4×4 normal matrix and solves it with Gaussian
elimination and partial pivoting (`algorithms/src/calibration.c`). It reports:

- **RMSE**: `sqrt(sum((d_pred - d_ref)^2) / N)`
- **maximum absolute residual**
- **R²**: `1 - SS_res / SS_tot`

A fit is rejected if the matrix is singular, `N < 5`, the pressure span is less
than 20 kPa, or the RMSE exceeds 0.05 m. The coefficients are written to
`firmware/config/calibration.json` and embedded through
`firmware/include/calibration_default.h` at build time.

### Ill-conditioning

Pressure and temperature are correlated during a cast (deeper water is usually
colder). If the design matrix is poorly conditioned, the interaction term becomes
unstable. The fitter checks the pivot magnitude; if `|pivot| < 1e-9` it drops the
interaction term and refits the three-term model. A warning is emitted and the
result is marked `interaction_disabled`.

## 4. Data collection

### 4.1 Reference depths

Use one of:

1. A surveyed vertical reference: a graduated lead line with a 1 kg weight, read to
   ±1 cm by two operators; or
2. A calibrated reference pressure logger co-located with the sonde; or
3. A known-depth basin for the low end (0, 0.5, 1, 2 m).

The reference must be measured at the pressure port, not at the water surface. For
a tethered sonde, record the line length and tilt; the pressure port depth is the
vertical distance, so use the surveyed depth, not the line counter.

### 4.2 Procedure

1. **Soak** the sonde in water for 15 minutes. Temperature equilibration matters
   more than pressure equilibration.
2. **Zero at the surface.** Hold the pressure port 1–2 cm below the surface, away
   from the propeller wash. Record 30 s. Enter `ZERO_CALIBRATE` with the known
   depth (0.01 m). This sets `c0` for the current air pressure; do not use this as
   the final calibration.
3. **Cast slowly.** Use at least 8 stations covering 0 to the maximum working depth,
   with 3 repeats at each. Pause 10 s at each station so the filter settles.
4. **Vary temperature.** If possible, take one cast in the morning and one in the
   afternoon, or at two sites with a 3–5 °C difference. This identifies `c2` and
   `c3`.
5. **Record** `p_water`, `p_air`, `T`, reference depth and timestamp as CSV. The
   ground station exports exactly these columns.
6. **Fit** with `scripts/fit_calibration.py` and inspect residuals versus depth
   and temperature.
7. **Validate** on a held-out station not used in the fit. Target RMSE ≤ 0.02 m and
   maximum error ≤ 0.04 m over 0–20 m.

### 4.3 Number of samples

The fitter stores up to 128 samples. More samples do not help if they are clustered
at one depth: the pressure span is what identifies `c1`. Aim for at least five
distinct depths spanning 80 % of the working range.

## 5. Applying the calibration

The payload stores the four coefficients in `config/calibration.json`:

```json
{
  "t_ref_c": 20.0,
  "c0": -0.012,
  "c1": 0.10197,
  "c2": 0.00042,
  "c3": -0.0000031,
  "rmse_m": 0.011,
  "samples": 42
}
```

`c1 = 1/(rho*g)` in kPa→m at the reference density; for fresh water at 20 °C this
is about 0.1020 m/kPa. The fitted value should be within 2 % of this; a larger
deviation indicates a sensor or reference problem.

At runtime:

1. Read both sensors back-to-back.
2. Compute gauge pressure and `p_kpa`.
3. Apply the polynomial.
4. Clamp negative depth to zero only for display; keep the signed value in the
   filter so surface waves do not bias the estimate upward.
5. Feed the median and Kalman stages.

## 6. Field checks

| Check | Pass criterion | Action if failed |
|---|---|---|
| Surface zero, calm water | \|d\| < 0.03 m for 30 s | re-zero; inspect air port |
| 1 m bucket | \|d - 1.00\| < 0.02 m | check membrane, fit low end |
| 5 m reference | \|d - 5.00\| < 0.03 m | refit span |
| Duplicate cast | difference < 0.02 m | check tether tilt, bottom type |
| Temperature drift | < 0.01 m/°C after fit | add interaction term |

## 7. Common problems

**Depth reads high by a constant.** The air reference is lower than the true
atmospheric pressure (blocked static port or tubing pinch). Clean the port and
re-zero.

**Depth oscillates at 0.3–0.8 Hz.** Wave-induced pressure at the sonde. Increase
the median window to 7 and reduce the Kalman measurement noise; do not over-smooth
the descent or bottom contact will be late.

**Depth drifts after 10 minutes.** Water is entering the sonde or the membrane is
deforming. Pressure-test the sonde to 0.5 bar and inspect the membrane.

**Depth jumps by metres.** I2C read corruption. Check the CRC/compensation path and
the cable shield; the median filter will reject isolated spikes but not a stream.
