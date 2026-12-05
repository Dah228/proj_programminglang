#include "search.h"

#include <math.h>
#include <stdlib.h>

static uint64_t next_random(uint64_t *state)
{
    *state += UINT64_C(0x9e3779b97f4a7c15);
    uint64_t value = *state;
    value = (value ^ (value >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    value = (value ^ (value >> 27)) * UINT64_C(0x94d049bb133111eb);
    return value ^ (value >> 31);
}

SearchStatus random_search(Objective *objective, double lower, double upper,
                           uint64_t seed, SearchResult *result)
{
    if (result == NULL) {
        return SEARCH_INVALID_ARGUMENT;
    }
    *result = (SearchResult){0};
    if (objective == NULL || objective->function == NULL || !isfinite(lower) || !isfinite(upper) ||
        lower >= upper) {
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
        double fraction = (double)(next_random(&seed) >> 11) * 0x1.0p-53;
        double x = lower < 0.0 && upper > 0.0
                       ? (1.0 - fraction) * lower + fraction * upper
                       : lower + fraction * (upper - lower);
        /* Floating-point rounding can otherwise include the upper endpoint. */
        x = fmax(lower, fmin(x, nextafter(upper, lower)));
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
