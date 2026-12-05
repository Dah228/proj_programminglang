#ifndef OBJECTIVE_H
#define OBJECTIVE_H

#include <stddef.h>

/* Return 1 after producing a value, or 0 if measurement failed. */
typedef int (*ObjectiveFunction)(double x, double *value, void *context);

typedef struct {
    const char *name;
    ObjectiveFunction function;
    /* Global maximum on the real line; all benchmark maxima lie in [-2, 4]. */
    double maximum_x;
    double maximum_value;
} ObjectiveDefinition;

typedef struct {
    size_t budget;
    size_t evaluations;
    ObjectiveFunction function;
    void *context;
} Objective;

typedef enum {
    OBJECTIVE_OK,
    OBJECTIVE_BUDGET_EXHAUSTED,
    OBJECTIVE_INVALID_ARGUMENT,
    OBJECTIVE_NONFINITE_RESULT,
    OBJECTIVE_CALLBACK_FAILED
} ObjectiveStatus;

/* f(x) = 1 - (x - 1)^2, with a maximum of 1 at x = 1. */
double objective_parabola(double x);

/* Gaussian peak: exp(-0.5 * ((x - 0.37) / 0.05)^2), max 1 at 0.37. */
double objective_narrow(double x);

/* Upper envelope of three Gaussian peaks, max 1 at x = 0.75.
 * Other peaks: height 0.8 at -1.5 and height 0.9 at 2.5. */
double objective_multimodal(double x);

/* Immutable built-in descriptor, or NULL for an unknown/NULL name. */
const ObjectiveDefinition *objective_lookup(const char *name);

void objective_init(Objective *objective, size_t budget);
void objective_init_custom(Objective *objective, size_t budget,
                            ObjectiveFunction function, void *context);

/* An actual function call consumes one evaluation, even if it overflows. */
ObjectiveStatus objective_evaluate(Objective *objective, double x, double *value);

#endif
