#ifndef OBJECTIVE_H
#define OBJECTIVE_H

#include <stddef.h>

/* Return 1 after producing a value, or 0 if measurement failed. */
typedef int (*ObjectiveFunction)(double x, double *value, void *context);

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

void objective_init(Objective *objective, size_t budget);
void objective_init_custom(Objective *objective, size_t budget,
                            ObjectiveFunction function, void *context);

/* An actual function call consumes one evaluation, even if it overflows. */
ObjectiveStatus objective_evaluate(Objective *objective, double x, double *value);

#endif
