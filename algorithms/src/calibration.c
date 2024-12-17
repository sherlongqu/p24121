#include "depth/calibration.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static int solve_linear(int n, double a[4][5], double *x)
{
    int col;
    int row;
    int pivot_row;
    double pivot;
    double factor;
    double tmp;

    for (col = 0; col < n; ++col) {
        pivot_row = col;
        for (row = col + 1; row < n; ++row) {
            if (fabs(a[row][col]) > fabs(a[pivot_row][col])) {
                pivot_row = row;
            }
        }

        pivot = a[pivot_row][col];
        if (fabs(pivot) < 1e-12) {
            return -1;
        }

        if (pivot_row != col) {
            for (int k = col; k <= n; ++k) {
                tmp = a[col][k];
                a[col][k] = a[pivot_row][k];
                a[pivot_row][k] = tmp;
            }
        }

        pivot = a[col][col];
        for (row = col + 1; row < n; ++row) {
            factor = a[row][col] / pivot;
            for (int k = col; k <= n; ++k) {
                a[row][k] -= factor * a[col][k];
            }
        }
    }

    for (row = n - 1; row >= 0; --row) {
        double sum = a[row][n];
        for (col = row + 1; col < n; ++col) {
            sum -= a[row][col] * x[col];
        }
        if (fabs(a[row][row]) < 1e-12) {
            return -1;
        }
        x[row] = sum / a[row][row];
    }

    return 0;
}

static int fit_with_terms(const calibration_set_t *set, int terms, double *coeff)
{
    double matrix[4][5];
    double t;
    double p;
    double basis[4];
    int i;
    int r;
    int c;

    memset(matrix, 0, sizeof(matrix));
    memset(coeff, 0, 4 * sizeof(double));

    for (i = 0; i < set->count; ++i) {
        const calibration_sample_t *s = &set->samples[i];
        t = (double)s->water_temp_c - (double)set->t_ref_c;
        p = (double)s->pressure_kpa;

        basis[0] = 1.0;
        basis[1] = p;
        basis[2] = t;
        basis[3] = p * t;

        for (r = 0; r < terms; ++r) {
            for (c = 0; c < terms; ++c) {
                matrix[r][c] += basis[r] * basis[c];
            }
            matrix[r][terms] += basis[r] * (double)s->reference_depth_m;
        }
    }

    return solve_linear(terms, matrix, coeff);
}

static double model_eval(const double *coeff, int terms, double p, double t)
{
    double depth = coeff[0] + coeff[1] * p + coeff[2] * t;
    if (terms == 4) {
        depth += coeff[3] * p * t;
    }
    return depth;
}

int calibration_fit(const calibration_set_t *set, calibration_result_t *result)
{
    double coeff[4] = {0.0, 0.0, 0.0, 0.0};
    double p_min = 0.0;
    double p_max = 0.0;
    double mean = 0.0;
    double ss_tot = 0.0;
    double ss_res = 0.0;
    double max_error = 0.0;
    double error;
    double t;
    double p;
    double predicted;
    int terms = 4;
    int i;
    int rc;

    if (set == NULL || result == NULL) {
        return -1;
    }
    if (set->count < CALIBRATION_MIN_SAMPLES) {
        return -1;
    }

    memset(result, 0, sizeof(*result));

    p_min = set->samples[0].pressure_kpa;
    p_max = p_min;
    for (i = 0; i < set->count; ++i) {
        const calibration_sample_t *s = &set->samples[i];
        if (!isfinite(s->pressure_kpa) || !isfinite(s->water_temp_c)
            || !isfinite(s->reference_depth_m)) {
            return -1;
        }
        if (s->pressure_kpa < p_min) {
            p_min = s->pressure_kpa;
        }
        if (s->pressure_kpa > p_max) {
            p_max = s->pressure_kpa;
        }
        mean += s->reference_depth_m;
    }

    if (p_max - p_min < 0.1) {
        return -1;
    }

    mean /= set->count;

    rc = fit_with_terms(set, 4, coeff);
    if (rc != 0) {
        terms = 3;
        rc = fit_with_terms(set, 3, coeff);
        if (rc != 0) {
            return -1;
        }
        result->interaction_disabled = 1;
    }

    for (i = 0; i < set->count; ++i) {
        const calibration_sample_t *s = &set->samples[i];
        t = (double)s->water_temp_c - (double)set->t_ref_c;
        p = (double)s->pressure_kpa;
        predicted = model_eval(coeff, terms, p, t);
        error = predicted - (double)s->reference_depth_m;
        ss_res += error * error;
        if (fabs(error) > max_error) {
            max_error = fabs(error);
        }
        ss_tot += ((double)s->reference_depth_m - mean)
                  * ((double)s->reference_depth_m - mean);
    }

    result->model.c0 = (float)coeff[0];
    result->model.c1 = (float)coeff[1];
    result->model.c2 = (float)coeff[2];
    result->model.c3 = (float)(terms == 4 ? coeff[3] : 0.0);
    result->model.t_ref_c = set->t_ref_c;
    result->n = set->count;
    result->rmse_m = (float)sqrt(ss_res / set->count);
    result->max_error_m = (float)max_error;
    result->r2 = ss_tot > 1e-12 ? (float)(1.0 - ss_res / ss_tot) : 1.0f;

    return 0;
}

void calibration_set_init(calibration_set_t *set, float t_ref_c)
{
    if (set == NULL) {
        return;
    }
    memset(set, 0, sizeof(*set));
    set->t_ref_c = isfinite(t_ref_c) ? t_ref_c : DEPTH_REF_TEMP_C;
}

int calibration_add(calibration_set_t *set,
                    float pressure_kpa,
                    float water_temp_c,
                    float reference_depth_m)
{
    calibration_sample_t *sample;

    if (set == NULL) {
        return -1;
    }
    if (set->count >= CALIBRATION_MAX_SAMPLES) {
        return -2;
    }
    if (!isfinite(pressure_kpa) || !isfinite(water_temp_c)
        || !isfinite(reference_depth_m)) {
        return -1;
    }

    sample = &set->samples[set->count++];
    sample->pressure_kpa = pressure_kpa;
    sample->water_temp_c = water_temp_c;
    sample->reference_depth_m = reference_depth_m;
    return 0;
}

float calibration_apply(const calibration_result_t *result,
                        float pressure_kpa,
                        float water_temp_c)
{
    if (result == NULL) {
        return 0.0f;
    }
    return depth_calibration_apply(&result->model, pressure_kpa, water_temp_c);
}
