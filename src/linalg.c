#include "linalg.h"

#include <math.h>
#include <stdint.h>

static int valid_square(const Matrix *matrix)
{
    return matrix != NULL && matrix->data != NULL && matrix->rows > 0 &&
           matrix->rows == matrix->cols && matrix->rows <= SIZE_MAX / matrix->cols &&
           matrix->rows * matrix->cols <= SIZE_MAX / sizeof(double);
}

double dot_product(const double *a, const double *b, size_t count)
{
    double sum = 0.0;
    for (size_t i = 0; i < count; i++) {
        sum += a[i] * b[i];
    }
    return sum;
}

LinalgStatus cholesky_factor(const Matrix *matrix, Matrix *lower)
{
    if (!valid_square(matrix) || !valid_square(lower) || matrix->rows != lower->rows ||
        matrix->data == lower->data) {
        return LINALG_INVALID_ARGUMENT;
    }
    size_t n = matrix->rows;
    for (size_t i = 0; i < n * n; i++) {
        if (!isfinite(matrix->data[i])) {
            return LINALG_NONFINITE;
        }
    }
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j < i; j++) {
            double a = matrix->data[i * n + j];
            double b = matrix->data[j * n + i];
            if (fabs(a - b) > 1e-12 * fmax(fabs(a), fabs(b))) {
                return LINALG_INVALID_ARGUMENT;
            }
        }
    }
    for (size_t i = 0; i < n * n; i++) {
        lower->data[i] = 0.0;
    }
    for (size_t i = 0; i < n; i++) {
        for (size_t j = 0; j <= i; j++) {
            double value = matrix->data[i * n + j] -
                           dot_product(&lower->data[i * n], &lower->data[j * n], j);
            if (!isfinite(value)) {
                return LINALG_NONFINITE;
            }
            if (i == j) {
                if (value <= 0.0) {
                    return LINALG_NOT_POSITIVE_DEFINITE;
                }
                lower->data[i * n + j] = sqrt(value);
            } else {
                double entry = value / lower->data[j * n + j];
                if (!isfinite(entry)) {
                    return LINALG_NONFINITE;
                }
                lower->data[i * n + j] = entry;
            }
        }
    }
    return LINALG_OK;
}

static LinalgStatus solve_triangular(const Matrix *lower, const double *b,
                                     double *x, int transpose)
{
    if (!valid_square(lower) || b == NULL || x == NULL || x == lower->data) {
        return LINALG_INVALID_ARGUMENT;
    }
    size_t n = lower->rows;
    for (size_t i = 0; i < n; i++) {
        if (!isfinite(b[i])) {
            return LINALG_NONFINITE;
        }
        for (size_t j = 0; j <= i; j++) {
            if (!isfinite(lower->data[i * n + j])) {
                return LINALG_NONFINITE;
            }
        }
        if (lower->data[i * n + i] == 0.0) {
            return LINALG_SINGULAR;
        }
    }
    for (size_t step = 0; step < n; step++) {
        size_t i = transpose ? n - 1 - step : step;
        double sum = 0.0;
        if (transpose) {
            for (size_t j = i + 1; j < n; j++) {
                sum += lower->data[j * n + i] * x[j];
            }
        } else {
            sum = dot_product(&lower->data[i * n], x, i);
        }
        double value = (b[i] - sum) / lower->data[i * n + i];
        if (!isfinite(value)) {
            return LINALG_NONFINITE;
        }
        x[i] = value;
    }
    return LINALG_OK;
}

LinalgStatus solve_lower(const Matrix *lower, const double *b, double *x)
{
    return solve_triangular(lower, b, x, 0);
}

LinalgStatus solve_lower_transpose(const Matrix *lower, const double *b, double *x)
{
    return solve_triangular(lower, b, x, 1);
}
