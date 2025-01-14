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

