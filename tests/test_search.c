#include "search.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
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
    Objective objective;
    SearchResult result = {0};
    objective_init(&objective, 7);
    CHECK(grid_search(&objective, -2.0, 4.0, &result) == SEARCH_OK);
    CHECK(result.count == 7 && objective.evaluations == 7);
    CHECK(result.best_index == 3);
    const double values[] = {-8.0, -3.0, 0.0, 1.0, 0.0, -3.0, -8.0};
    const double history[] = {-8.0, -3.0, 0.0, 1.0, 1.0, 1.0, 1.0};
    for (size_t i = 0; i < result.count; i++) {
        CHECK(fabs(result.observations[i].x - (-2.0 + (double)i)) < 1e-14);
        CHECK(fabs(result.observations[i].value - values[i]) < 1e-14);
        CHECK(fabs(result.observations[i].best_value - history[i]) < 1e-14);
    }
    double value;
    CHECK(objective_evaluate(&objective, 1.0, &value) == OBJECTIVE_BUDGET_EXHAUSTED);
    search_result_free(&result);
    CHECK(result.observations == NULL && result.count == 0);
    search_result_free(&result);

    objective_init(&objective, 1);
    CHECK(grid_search(&objective, -4.0, -1.0, &result) == SEARCH_OK);
    CHECK(result.count == 1 && objective.evaluations == 1);
    CHECK(result.observations[0].x == -2.5);
    CHECK(result.observations[0].best_value == -11.25);
    search_result_free(&result);

    objective_init(&objective, 2);
    CHECK(grid_search(&objective, -2.0, 4.0, &result) == SEARCH_OK);
    CHECK(result.count == 2 && objective.evaluations == 2);
    CHECK(result.observations[0].x == -2.0);
    CHECK(result.observations[1].x == 4.0);
    CHECK(result.best_index == 0);
    search_result_free(&result);

    /* A finer grid approaches the maximum without containing x = 1. */
    double previous_error = DBL_MAX;
    const size_t budgets[] = {2, 4, 10, 100};
    for (size_t j = 0; j < sizeof(budgets) / sizeof(budgets[0]); j++) {
        objective_init(&objective, budgets[j]);
        CHECK(grid_search(&objective, 0.0, 2.0, &result) == SEARCH_OK);
        CHECK(result.count == budgets[j] && objective.evaluations == budgets[j]);
        double error = 1.0 - result.observations[result.best_index].value;
        CHECK(error >= 0.0 && error < previous_error);
        double spacing = 2.0 / (double)(budgets[j] - 1);
        CHECK(error <= spacing * spacing / 4.0 + 1e-14);
        previous_error = error;
        search_result_free(&result);
    }

    /* Previously consumed evaluations are not available to the grid. */
    objective_init(&objective, 4);
    CHECK(objective_evaluate(&objective, 1.0, &value) == OBJECTIVE_OK);
    CHECK(grid_search(&objective, 0.0, 2.0, &result) == SEARCH_OK);
    CHECK(result.count == 3 && objective.evaluations == 4);
    CHECK(result.observations[1].x == 1.0);
    search_result_free(&result);

    objective_init(&objective, 0);
    CHECK(grid_search(&objective, 0.0, 2.0, &result) == SEARCH_BUDGET_EXHAUSTED);
    CHECK(objective.evaluations == 0 && result.observations == NULL);
    objective_init(&objective, 1);
    CHECK(grid_search(&objective, 2.0, 0.0, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(grid_search(&objective, 1.0, 1.0, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(grid_search(&objective, NAN, 2.0, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(grid_search(&objective, 0.0, INFINITY, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(grid_search(NULL, 0.0, 2.0, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(grid_search(&objective, 0.0, 2.0, NULL) == SEARCH_INVALID_ARGUMENT);
    CHECK(objective.evaluations == 0);

    objective_init(&objective, SIZE_MAX);
    CHECK(grid_search(&objective, 0.0, 2.0, &result) == SEARCH_ALLOCATION_FAILED);
    CHECK(objective.evaluations == 0 && result.observations == NULL);

    /* An overflowing measurement preserves the preceding valid observations. */
    objective_init(&objective, 2);
    CHECK(grid_search(&objective, 0.0, DBL_MAX, &result) == SEARCH_EVALUATION_FAILED);
    CHECK(objective.evaluations == 2 && result.count == 1);
    CHECK(result.observations[0].x == 0.0 && result.observations[0].value == 0.0);
    search_result_free(&result);

    objective_init(&objective, 1);
    CHECK(grid_search(&objective, -DBL_MAX, DBL_MAX, &result) == SEARCH_OK);
    CHECK(result.observations[0].x == 0.0);
    search_result_free(&result);
    search_result_free(NULL);
    return EXIT_SUCCESS;
}
