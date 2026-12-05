#include "objective.h"

#include <math.h>
#include <string.h>

double objective_parabola(double x)
{
    double offset = x - 1.0;
    return 1.0 - offset * offset;
}

static double gaussian_peak(double x, double center, double width)
{
    double scaled = (x - center) / width;
    return exp(-0.5 * scaled * scaled);
}

double objective_narrow(double x)
{
    return gaussian_peak(x, 0.37, 0.05);
}

double objective_multimodal(double x)
{
    double left = 0.8 * gaussian_peak(x, -1.5, 0.3);
    double middle = gaussian_peak(x, 0.75, 0.2);
    double right = 0.9 * gaussian_peak(x, 2.5, 0.4);
    return fmax(left, fmax(middle, right));
}

static int measure_parabola(double x, double *value, void *context)
{
    (void)context;
    *value = objective_parabola(x);
    return 1;
}

static int measure_narrow(double x, double *value, void *context)
{
    (void)context;
    *value = objective_narrow(x);
    return 1;
}

static int measure_multimodal(double x, double *value, void *context)
{
    (void)context;
    *value = objective_multimodal(x);
    return 1;
}

const ObjectiveDefinition *objective_lookup(const char *name)
{
    static const ObjectiveDefinition definitions[] = {
        {"parabola", measure_parabola, 1.0, 1.0},
        {"narrow", measure_narrow, 0.37, 1.0},
        {"multimodal", measure_multimodal, 0.75, 1.0}
    };
    if (name == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(definitions) / sizeof(definitions[0]); i++) {
        if (strcmp(name, definitions[i].name) == 0) {
            return &definitions[i];
        }
    }
    return NULL;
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
