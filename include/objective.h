#ifndef OBJECTIVE_H
#define OBJECTIVE_H

#include <stddef.h>

typedef struct {
    size_t budget;
    size_t evaluations;
} Objective;

typedef enum {
    OBJECTIVE_OK,
    OBJECTIVE_BUDGET_EXHAUSTED,
    OBJECTIVE_INVALID_ARGUMENT,
    OBJECTIVE_NONFINITE_RESULT
} ObjectiveStatus;

/* f(x) = 1 - (x - 1)^2, with a maximum of 1 at x = 1. */
double objective_parabola(double x);

void objective_init(Objective *objective, size_t budget);

/* An actual function call consumes one evaluation, even if it overflows. */
ObjectiveStatus objective_evaluate(Objective *objective, double x, double *value);

#endif
