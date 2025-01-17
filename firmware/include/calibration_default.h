#ifndef CALIBRATION_DEFAULT_H
#define CALIBRATION_DEFAULT_H

/*
 * Default depth calibration, fitted on the 2025-06 validation set.
 * Regenerate with scripts/fit_calibration.py and keep this header and
 * firmware/config/calibration.json in sync.
 */
#define FW_CAL_T_REF_C 20.0f
#define FW_CAL_C0 (-0.012f)
#define FW_CAL_C1 (0.10205f)
#define FW_CAL_C2 (0.00042f)
#define FW_CAL_C3 (-0.0000031f)

#endif /* CALIBRATION_DEFAULT_H */
