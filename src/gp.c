#include "gp.h"
#include "linalg.h"

#include <math.h>
#include <float.h>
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

static int fitted_model(const GaussianProcess *model)
{
    return model != NULL && model->count > 0 && model->x != NULL && model->alpha != NULL &&
           model->lower.data != NULL && model->lower.rows == model->count &&
           model->lower.cols == model->count && valid_parameters(model->parameters) &&
           model->count <= SIZE_MAX / model->count &&
           model->count * model->count <= SIZE_MAX / sizeof(double) &&
           model->count <= SIZE_MAX / (2 * sizeof(double));
}

static GPStatus predict_with_workspace(const GaussianProcess *model, double x,
                                       double *workspace, double *mean, double *stddev)
{
    double *kernel = workspace;
    double *solved = workspace + model->count;
    for (size_t i = 0; i < model->count; i++) {
        kernel[i] = gp_rbf_kernel(x, model->x[i], model->parameters);
    }
    if (solve_lower(&model->lower, kernel, solved) != LINALG_OK) {
        return GP_NUMERICAL_ERROR;
    }
    double predicted_mean = dot_product(kernel, model->alpha, model->count);
    double reduction = dot_product(solved, solved, model->count);
    double prior = model->parameters.kernel_variance;
    double variance = prior - reduction;
    /* Cancellation at training points may leave a tiny negative variance. */
    double tolerance = 64.0 * DBL_EPSILON * fmax(prior, reduction);
    if (!isfinite(predicted_mean) || !isfinite(reduction) || variance < -tolerance) {
        return GP_NUMERICAL_ERROR;
    }
    *mean = predicted_mean;
    *stddev = sqrt(fmax(0.0, variance));
    return GP_OK;
}

GPStatus gp_predict(const GaussianProcess *model, double x, double *mean, double *stddev)
{
    if (!fitted_model(model) || !isfinite(x) || mean == NULL || stddev == NULL || mean == stddev) {
        return GP_INVALID_ARGUMENT;
    }
    double *workspace = malloc(2 * model->count * sizeof(*workspace));
    if (workspace == NULL) {
        return GP_ALLOCATION_FAILED;
    }
    GPStatus status = predict_with_workspace(model, x, workspace, mean, stddev);
    free(workspace);
    return status;
}

GPStatus gp_predict_grid(const GaussianProcess *model, double lower, double upper,
                         size_t count, GPPrediction *predictions)
{
    if (!fitted_model(model) || predictions == NULL || count == 0 ||
        count > SIZE_MAX / sizeof(*predictions) ||
        !isfinite(lower) || !isfinite(upper) || lower >= upper) {
        return GP_INVALID_ARGUMENT;
    }
    double *workspace = malloc(2 * model->count * sizeof(*workspace));
    if (workspace == NULL) {
        return GP_ALLOCATION_FAILED;
    }
    GPStatus status = GP_OK;
    for (size_t i = 0; i < count; i++) {
        double fraction = count == 1 ? 0.5 : (double)i / (double)(count - 1);
        double x = lower < 0.0 && upper > 0.0
                       ? (1.0 - fraction) * lower + fraction * upper
                       : lower + fraction * (upper - lower);
        if (count > 1 && i == 0) {
            x = lower;
        } else if (count > 1 && i == count - 1) {
            x = upper;
        }
        double mean;
        double stddev;
        status = predict_with_workspace(model, x, workspace, &mean, &stddev);
        if (status != GP_OK) {
            break;
        }
        predictions[i] = (GPPrediction){x, mean, stddev};
    }
    free(workspace);
    return status;
}
