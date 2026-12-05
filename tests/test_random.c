#include "search.h"
#include "test_support.h"

#include <float.h>

typedef struct {
    size_t calls;
    size_t fail_after;
} Measurements;

static int zero_function(double x, double *value, void *context)
{
    (void)x;
    Measurements *measurements = context;
    measurements->calls++;
    *value = 0.0;
    return measurements->calls <= measurements->fail_after;
}

int main(void)
{
    Objective objective;
    SearchResult first = {0};
    SearchResult repeated = {0};
    SearchResult different = {0};
    objective_init(&objective, 16);
    CHECK(random_search(&objective, 0.0, 1.0, 0, &first) == SEARCH_OK);
    CHECK(first.count == 16 && objective.evaluations == 16);
    /* Fixed SplitMix64 vectors for seed 0 pin down the generator and mapping. */
    CHECK(first.observations[0].x == (double)(UINT64_C(0xe220a8397b1dcdaf) >> 11) * 0x1.0p-53);
    CHECK(first.observations[1].x == (double)(UINT64_C(0x6e789e6aa1b965f4) >> 11) * 0x1.0p-53);
    objective_init(&objective, 16);
    CHECK(random_search(&objective, 0.0, 1.0, 0, &repeated) == SEARCH_OK);
    objective_init(&objective, 16);
    CHECK(random_search(&objective, 0.0, 1.0, 42, &different) == SEARCH_OK);
    CHECK(first.observations[0].x != different.observations[0].x);
    double best = -DBL_MAX;
    for (size_t i = 0; i < first.count; i++) {
        CHECK(first.observations[i].x == repeated.observations[i].x);
        CHECK(first.observations[i].value == repeated.observations[i].value);
        CHECK(first.observations[i].x >= 0.0 && first.observations[i].x < 1.0);
        CHECK(first.observations[i].value == objective_parabola(first.observations[i].x));
        best = fmax(best, first.observations[i].value);
        CHECK(first.observations[i].best_value == best);
    }
    CHECK(first.observations[first.best_index].value == best);
    search_result_free(&repeated);
    search_result_free(&different);
    objective_init(&objective, 3);
    CHECK(random_search(&objective, 0.0, 1.0, 0, &repeated) == SEARCH_OK);
    for (size_t i = 0; i < 3; i++) {
        CHECK(first.observations[i].x == repeated.observations[i].x);
    }
    search_result_free(&first);
    search_result_free(&repeated);

    Measurements measurements = {0, SIZE_MAX};
    objective_init_custom(&objective, 32, zero_function, &measurements);
    CHECK(random_search(&objective, -DBL_MAX, DBL_MAX, UINT64_MAX, &first) == SEARCH_OK);
    CHECK(measurements.calls == 32 && objective.evaluations == 32 && first.count == 32);
    CHECK(first.best_index == 0);
    for (size_t i = 0; i < first.count; i++) {
        CHECK(isfinite(first.observations[i].x));
        CHECK(first.observations[i].x >= -DBL_MAX && first.observations[i].x < DBL_MAX);
    }
    search_result_free(&first);
    objective_init(&objective, 3);
    CHECK(random_search(&objective, 1.0, nextafter(1.0, 2.0), 0, &first) == SEARCH_OK);
    for (size_t i = 0; i < 3; i++) {
        CHECK(first.observations[i].x == 1.0);
    }
    search_result_free(&first);

    objective_init(&objective, 5);
    double value;
    CHECK(objective_evaluate(&objective, 0.0, &value) == OBJECTIVE_OK);
    CHECK(random_search(&objective, -2.0, 4.0, 42, &first) == SEARCH_OK);
    CHECK(first.count == 4 && objective.evaluations == 5);
    search_result_free(&first);
    CHECK(random_search(&objective, 0.0, 1.0, 0, &first) == SEARCH_BUDGET_EXHAUSTED);
    objective_init(&objective, 0);
    CHECK(random_search(&objective, 0.0, 1.0, 0, &first) == SEARCH_BUDGET_EXHAUSTED);
    objective_init(&objective, 1);
    CHECK(random_search(NULL, 0.0, 1.0, 0, &first) == SEARCH_INVALID_ARGUMENT);
    CHECK(random_search(&objective, 0.0, 1.0, 0, NULL) == SEARCH_INVALID_ARGUMENT);
    CHECK(random_search(&objective, 1.0, 0.0, 0, &first) == SEARCH_INVALID_ARGUMENT);
    CHECK(random_search(&objective, 1.0, 1.0, 0, &first) == SEARCH_INVALID_ARGUMENT);
    CHECK(random_search(&objective, NAN, 1.0, 0, &first) == SEARCH_INVALID_ARGUMENT);
    CHECK(random_search(&objective, 0.0, INFINITY, 0, &first) == SEARCH_INVALID_ARGUMENT);
    CHECK(objective.evaluations == 0);
    objective_init(&objective, SIZE_MAX);
    CHECK(random_search(&objective, 0.0, 1.0, 0, &first) == SEARCH_ALLOCATION_FAILED);

    measurements = (Measurements){0, 2};
    objective_init_custom(&objective, 5, zero_function, &measurements);
    CHECK(random_search(&objective, 0.0, 1.0, 0, &first) == SEARCH_EVALUATION_FAILED);
    CHECK(first.count == 2 && objective.evaluations == 3 && measurements.calls == 3);
    search_result_free(&first);
    return EXIT_SUCCESS;
}
