#include "objective.h"

#include <math.h>

double objective_parabola(double x)
{
    double offset = x - 1.0;
    return 1.0 - offset * offset;
}

static int measure_parabola(double x, double *value, void *context)
{
    (void)context;
    *value = objective_parabola(x);
    return 1;
}

void objective_init_custom(Objective *objective, size_t budget,
                            ObjectiveFunction function, void *context)
{
    objective->budget = budget;
    objective->evaluations = 0;
    objective->function = function;
    objective->context = context;
}

void objective_init(Objective *objective, size_t budget)
{
    objective_init_custom(objective, budget, measure_parabola, NULL);
}

ObjectiveStatus objective_evaluate(Objective *objective, double x, double *value)
{
    if (objective == NULL || value == NULL || !isfinite(x) || objective->function == NULL) {
        return OBJECTIVE_INVALID_ARGUMENT;
    }
    if (objective->evaluations >= objective->budget) {
        return OBJECTIVE_BUDGET_EXHAUSTED;
    }

    objective->evaluations++;
    double result = NAN;
    if (!objective->function(x, &result, objective->context)) {
        return OBJECTIVE_CALLBACK_FAILED;
    }
    if (!isfinite(result)) {
        return OBJECTIVE_NONFINITE_RESULT;
    }
    *value = result;
    return OBJECTIVE_OK;
}
