#include "gp.h"
#include "linalg.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

static int valid_parameters(GPParameters parameters)
{
    return isfinite(parameters.length_scale) && parameters.length_scale > 0.0 &&
           isfinite(parameters.kernel_variance) && parameters.kernel_variance > 0.0 &&
           isfinite(parameters.jitter) && parameters.jitter >= 0.0;
}

double gp_rbf_kernel(double x, double y, GPParameters parameters)
{
    if (!valid_parameters(parameters) || !isfinite(x) || !isfinite(y)) {
        return NAN;
    }
    double difference = x - y;
    double distance;
    if (isfinite(difference)) {
        distance = difference / parameters.length_scale;
    } else {
        /* Divide first when subtracting opposite large coordinates overflows. */
        distance = x / parameters.length_scale - y / parameters.length_scale;
    }
    return parameters.kernel_variance * exp(-0.5 * distance * distance);
}

void gp_free(GaussianProcess *model)
{
    if (model != NULL) {
        free(model->x);
        free(model->alpha);
        matrix_free(&model->lower);
        *model = (GaussianProcess){0};
    }
}

GPStatus gp_fit(GaussianProcess *model, const Observation *observations,
                size_t count, GPParameters parameters)
{
    if (model == NULL || observations == NULL || count == 0 || !valid_parameters(parameters)) {
        return GP_INVALID_ARGUMENT;
    }
    if (count > SIZE_MAX / count || count * count > SIZE_MAX / sizeof(double)) {
        return GP_ALLOCATION_FAILED;
    }
    for (size_t i = 0; i < count; i++) {
        if (!isfinite(observations[i].x) || !isfinite(observations[i].value)) {
            return GP_INVALID_ARGUMENT;
        }
    }

    GaussianProcess fitted = {0};
    Matrix covariance = {0};
    GPStatus status = GP_ALLOCATION_FAILED;
    if (matrix_create(&covariance, count, count) != MATRIX_OK ||
        matrix_create(&fitted.lower, count, count) != MATRIX_OK) {
        goto cleanup;
    }
    fitted.x = malloc(count * sizeof(*fitted.x));
    fitted.alpha = malloc(count * sizeof(*fitted.alpha));
    if (fitted.x == NULL || fitted.alpha == NULL) {
        goto cleanup;
    }
    fitted.count = count;
    fitted.parameters = parameters;
    for (size_t i = 0; i < count; i++) {
        fitted.x[i] = observations[i].x;
        fitted.alpha[i] = observations[i].value;
        for (size_t j = 0; j <= i; j++) {
            double value = gp_rbf_kernel(observations[i].x, observations[j].x, parameters);
            if (i == j) {
                value += parameters.jitter;
            }
            covariance.data[i * count + j] = value;
            covariance.data[j * count + i] = value;
        }
    }
    status = GP_NUMERICAL_ERROR;
    if (cholesky_factor(&covariance, &fitted.lower) != LINALG_OK ||
        solve_lower(&fitted.lower, fitted.alpha, fitted.alpha) != LINALG_OK ||
        solve_lower_transpose(&fitted.lower, fitted.alpha, fitted.alpha) != LINALG_OK) {
        goto cleanup;
    }
    gp_free(model);
    *model = fitted;
    fitted = (GaussianProcess){0};
    status = GP_OK;

cleanup:
    matrix_free(&covariance);
    gp_free(&fitted);
    return status;
}
