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
