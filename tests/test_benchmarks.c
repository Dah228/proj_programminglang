#include "objective.h"
#include "ucb.h"
#include "ei.h"
#include "test_support.h"

int main(void)
{
    CHECK(objective_lookup(NULL) == NULL);
    CHECK(objective_lookup("unknown") == NULL);
    CHECK(objective_narrow(0.37) == 1.0);
    CHECK(close_enough(objective_narrow(0.42), exp(-0.5)));
    CHECK(objective_narrow(0.0) < 1e-10);
    CHECK(objective_multimodal(-1.5) == 0.8);
    CHECK(objective_multimodal(0.75) == 1.0);
    CHECK(objective_multimodal(2.5) == 0.9);
    const double peaks[] = {-1.5, 0.75, 2.5};
    for (size_t i = 0; i < 3; i++) {
        CHECK(objective_multimodal(peaks[i]) > objective_multimodal(peaks[i] - 0.05));
        CHECK(objective_multimodal(peaks[i]) > objective_multimodal(peaks[i] + 0.05));
    }
    const char *names[] = {"parabola", "narrow", "multimodal"};
    for (size_t function = 0; function < 3; function++) {
        const ObjectiveDefinition *definition = objective_lookup(names[function]);
        CHECK(definition != NULL);
        double value;
        CHECK(definition->function(definition->maximum_x, &value, NULL));
        CHECK(value == definition->maximum_value);
        for (size_t i = 0; i <= 1000; i++) {
            double x = -2.0 + 6.0 * (double)i / 1000.0;
            CHECK(definition->function(x, &value, NULL));
            CHECK(isfinite(value) && value <= definition->maximum_value);
        }
        for (size_t strategy = 0; strategy < 4; strategy++) {
            Objective objective;
            objective_init_custom(&objective, 12, definition->function, NULL);
            SearchResult result = {0};
            SearchStatus status;
            if (strategy == 0) {
                status = grid_search(&objective, -2.0, 4.0, &result);
            } else if (strategy == 1) {
                status = random_search(&objective, -2.0, 4.0, 42, &result);
            } else if (strategy == 2) {
                UCBParameters parameters = {3, 61, 2.0, {0.4, 1.0, 1e-10}};
                status = ucb_search(&objective, -2.0, 4.0, parameters, &result);
            } else {
                EIParameters parameters = {3, 61, 0.01, {0.4, 1.0, 1e-10}};
                status = ei_search(&objective, -2.0, 4.0, parameters, &result);
            }
            CHECK(status == SEARCH_OK && result.count == 12 && objective.evaluations == 12);
            double best = -INFINITY;
            for (size_t i = 0; i < result.count; i++) {
                CHECK(definition->function(result.observations[i].x, &value, NULL));
                CHECK(value == result.observations[i].value);
                best = fmax(best, value);
                CHECK(result.observations[i].best_value == best);
            }
            CHECK(result.observations[result.best_index].value == best);
            search_result_free(&result);
        }
    }
    return EXIT_SUCCESS;
}
