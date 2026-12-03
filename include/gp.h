#ifndef GP_H
#define GP_H

#include "matrix.h"
#include "search.h"

typedef struct {
    double length_scale;
    double kernel_variance;
    /* Absolute nonnegative diagonal regularization, in function-value units squared. */
    double jitter;
} GPParameters;

typedef struct {
    size_t count;
    double *x;
    double *alpha;
    Matrix lower;
    GPParameters parameters;
} GaussianProcess;

typedef enum {
    GP_OK,
    GP_INVALID_ARGUMENT,
    GP_ALLOCATION_FAILED,
    GP_NUMERICAL_ERROR
} GPStatus;

/* k(x, y) = variance * exp(-0.5 * ((x - y) / length_scale)^2).
 * Returns NAN for invalid parameters or nonfinite coordinates. */
double gp_rbf_kernel(double x, double y, GPParameters parameters);

/* Zero-mean GP: solve (K + jitter I) alpha = observations.value.
 * Initialize model to zero. A successful fit replaces its owned buffers;
 * on failure the previous fit remains intact. best_value is not used.
 * Coordinates and coefficients are copied; observations remain caller-owned. */
GPStatus gp_fit(GaussianProcess *model, const Observation *observations,
                size_t count, GPParameters parameters);
void gp_free(GaussianProcess *model);

#endif
