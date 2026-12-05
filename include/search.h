#ifndef SEARCH_H
#define SEARCH_H

#include "objective.h"
#include <stdint.h>

typedef struct {
    double x;
    double value;
    double best_value;
} Observation;

typedef struct {
    Observation *observations;
    size_t count;
    size_t best_index;
} SearchResult;

typedef enum {
    SEARCH_OK,
    SEARCH_INVALID_ARGUMENT,
    SEARCH_BUDGET_EXHAUSTED,
    SEARCH_ALLOCATION_FAILED,
    SEARCH_EVALUATION_FAILED,
    SEARCH_MODEL_FAILED,
    SEARCH_CANDIDATES_EXHAUSTED
} SearchStatus;

/* Use the remaining budget. Visit both endpoints from left to right when
 * there are at least two measurements; otherwise measure the midpoint.
 * Equal best values keep the first observation. Pass an empty result and
 * call search_result_free afterwards, including after a failed search. */
SearchStatus grid_search(Objective *objective, double lower, double upper,
                         SearchResult *result);

/* Uniform sampling with replacement in [lower, upper), using SplitMix64 and
 * the high 53 bits of each output. The same seed gives the same coordinates
 * across runs, independently of libc rand(). Seed 0 is valid.
 * Use the remaining budget; free the result even after failure. */
SearchStatus random_search(Objective *objective, double lower, double upper,
                           uint64_t seed, SearchResult *result);

void search_result_free(SearchResult *result);

#endif
