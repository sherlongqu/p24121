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
