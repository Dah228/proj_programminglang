#include "search.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

static double grid_point(double lower, double upper, size_t index, size_t count)
{
    if (count > 1 && index == 0) {
        return lower;
    }
    if (count > 1 && index == count - 1) {
        return upper;
    }
    double fraction = count == 1 ? 0.5 : (double)index / (double)(count - 1);
    if (lower < 0.0 && upper > 0.0) {
        return (1.0 - fraction) * lower + fraction * upper;
    }
    return lower + fraction * (upper - lower);
}

SearchStatus grid_search(Objective *objective, double lower, double upper,
                         SearchResult *result)
{
    if (result == NULL) {
        return SEARCH_INVALID_ARGUMENT;
    }
    *result = (SearchResult){0};
    if (objective == NULL || !isfinite(lower) || !isfinite(upper) || lower >= upper) {
        return SEARCH_INVALID_ARGUMENT;
    }
    if (objective->evaluations >= objective->budget) {
        return SEARCH_BUDGET_EXHAUSTED;
    }
    size_t count = objective->budget - objective->evaluations;
    if (count > SIZE_MAX / sizeof(*result->observations)) {
        return SEARCH_ALLOCATION_FAILED;
    }
    result->observations = malloc(count * sizeof(*result->observations));
    if (result->observations == NULL) {
        return SEARCH_ALLOCATION_FAILED;
    }

    for (size_t i = 0; i < count; i++) {
        double x = grid_point(lower, upper, i, count);
        double value;
        if (objective_evaluate(objective, x, &value) != OBJECTIVE_OK) {
            return SEARCH_EVALUATION_FAILED;
        }
        if (i == 0 || value > result->observations[result->best_index].value) {
            result->best_index = i;
        }
        result->observations[i] = (Observation){x, value, value};
        result->observations[i].best_value = result->observations[result->best_index].value;
        result->count++;
    }
    return SEARCH_OK;
}

void search_result_free(SearchResult *result)
{
    if (result != NULL) {
        free(result->observations);
        *result = (SearchResult){0};
    }
}
