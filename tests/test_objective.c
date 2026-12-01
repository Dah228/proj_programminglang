#include "objective.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
        return EXIT_FAILURE; \
    } \
} while (0)

int main(void)
{
    CHECK(objective_parabola(1.0) == 1.0);
    CHECK(objective_parabola(0.0) == 0.0);
    CHECK(objective_parabola(2.0) == 0.0);
    CHECK(objective_parabola(-1.0) == -3.0);

    Objective objective;
    objective_init(&objective, 2);
    CHECK(objective.evaluations == 0);
    double value = 42.0;
    CHECK(objective_evaluate(&objective, NAN, &value) == OBJECTIVE_INVALID_ARGUMENT);
    CHECK(objective_evaluate(&objective, INFINITY, &value) == OBJECTIVE_INVALID_ARGUMENT);
    CHECK(objective_evaluate(&objective, 1.0, NULL) == OBJECTIVE_INVALID_ARGUMENT);
    CHECK(objective_evaluate(NULL, 1.0, &value) == OBJECTIVE_INVALID_ARGUMENT);
    CHECK(objective.evaluations == 0);
    CHECK(value == 42.0);
    CHECK(objective_evaluate(&objective, 1.0, &value) == OBJECTIVE_OK);
    CHECK(value == 1.0 && objective.evaluations == 1);
    CHECK(objective_evaluate(&objective, -1.0, &value) == OBJECTIVE_OK);
    CHECK(value == -3.0 && objective.evaluations == 2);
    CHECK(objective_evaluate(&objective, 0.0, &value) == OBJECTIVE_BUDGET_EXHAUSTED);
    CHECK(value == -3.0 && objective.evaluations == 2);

    objective_init(&objective, 0);
    CHECK(objective_evaluate(&objective, 1.0, &value) == OBJECTIVE_BUDGET_EXHAUSTED);
    CHECK(objective.evaluations == 0);

    objective_init(&objective, 1);
    CHECK(objective_evaluate(&objective, DBL_MAX, &value) == OBJECTIVE_NONFINITE_RESULT);
    CHECK(objective.evaluations == 1);
    return EXIT_SUCCESS;
}
