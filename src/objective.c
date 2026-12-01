#include "objective.h"

#include <math.h>

double objective_parabola(double x)
{
    double offset = x - 1.0;
    return 1.0 - offset * offset;
}

void objective_init(Objective *objective, size_t budget)
{
    objective->budget = budget;
    objective->evaluations = 0;
}

ObjectiveStatus objective_evaluate(Objective *objective, double x, double *value)
{
    if (objective == NULL || value == NULL || !isfinite(x)) {
        return OBJECTIVE_INVALID_ARGUMENT;
    }
    if (objective->evaluations >= objective->budget) {
        return OBJECTIVE_BUDGET_EXHAUSTED;
    }

    objective->evaluations++;
    double result = objective_parabola(x);
    if (!isfinite(result)) {
        return OBJECTIVE_NONFINITE_RESULT;
    }
    *value = result;
    return OBJECTIVE_OK;
}
