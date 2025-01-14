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

