#include "ei.h"
#include "ucb.h"
#include "test_support.h"

#include <float.h>
#include <stdint.h>

typedef struct {
    size_t calls;
} Measurements;

static int measure(double x, double *value, void *context)
{
    Measurements *measurements = context;
    measurements->calls++;
    *value = 3.0 - (x - 0.37) * (x - 0.37);
    return 1;
}

int main(void)
{
    CHECK(close_enough(ei_score(0.0, 1.0, 0.0, 0.0), 0.3989422804014327));
    CHECK(close_enough(ei_score(1.0, 1.0, 0.0, 0.0), 1.0833154705876864));
    CHECK(close_enough(ei_score(-1.0, 1.0, 0.0, 0.0), 0.0833154705876863));
    CHECK(close_enough(ei_score(0.0, 2.0, 0.0, 0.0), 0.7978845608028654));
    CHECK(close_enough(ei_score(2.0, 1.0, 1.0, 0.5), 0.697796557401306));
    CHECK(ei_score(3.0, 0.0, 1.0, 0.5) == 1.5);
    CHECK(ei_score(1.0, 0.0, 1.0, 0.0) == 0.0);
    CHECK(ei_score(0.0, 0.0, 1.0, 0.0) == 0.0);
    CHECK(ei_score(1.0, DBL_MIN, 0.0, 0.0) == 1.0);
    CHECK(ei_score(-1.0, DBL_MIN, 0.0, 0.0) == 0.0);
    CHECK(ei_score(-10.0, 1.0, 0.0, 0.0) > 0.0);
    CHECK(ei_score(1.0, 1.0, 0.0, 0.5) < ei_score(1.0, 1.0, 0.0, 0.0));
    CHECK(isnan(ei_score(NAN, 1.0, 0.0, 0.0)));
    CHECK(isnan(ei_score(0.0, -1.0, 0.0, 0.0)));
    CHECK(isnan(ei_score(0.0, INFINITY, 0.0, 0.0)));
    CHECK(isnan(ei_score(0.0, 1.0, INFINITY, 0.0)));
    CHECK(isnan(ei_score(0.0, 1.0, 0.0, -1.0)));
    CHECK(isnan(ei_score(0.0, 1.0, 0.0, NAN)));
    CHECK(isnan(ei_score(DBL_MAX, 1.0, -DBL_MAX, 0.0)));

    EIParameters parameters = {3, 41, 0.01, {0.5, 1.0, 1e-10}};
    const size_t budgets[] = {1, 2, 3, 9};
    for (size_t run = 0; run < sizeof(budgets) / sizeof(budgets[0]); run++) {
        Objective objective;
        Measurements measurements = {0};
        objective_init_custom(&objective, budgets[run], measure, &measurements);
        SearchResult result = {0};
        CHECK(ei_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_OK);
        CHECK(result.count == budgets[run] && objective.evaluations == budgets[run]);
        CHECK(measurements.calls == budgets[run]);
        double best = -DBL_MAX;
        for (size_t i = 0; i < result.count; i++) {
            double x = result.observations[i].x;
            CHECK(x >= 0.0 && x <= 2.0);
            CHECK(close_enough(result.observations[i].value, 3.0 - (x - 0.37) * (x - 0.37)));
            best = fmax(best, result.observations[i].value);
            CHECK(result.observations[i].best_value == best);
            for (size_t j = 0; j < i; j++) {
                CHECK(x != result.observations[j].x);
            }
        }
        CHECK(result.observations[result.best_index].value == best);

        GaussianProcess model = {0};
        for (size_t step = parameters.initial_points; step < result.count; step++) {
            CHECK(gp_fit(&model, result.observations, step, parameters.gp) == GP_OK);
            double incumbent = result.observations[step - 1].best_value;
            double highest = -1.0;
            double expected_x = -1.0;
            for (size_t candidate = 0; candidate < parameters.candidate_points; candidate++) {
                double x = 2.0 * (double)candidate / (double)(parameters.candidate_points - 1);
                int used = 0;
                for (size_t i = 0; i < step; i++) {
                    if (fabs(x - result.observations[i].x) < 1e-14) {
                        used = 1;
                    }
                }
                if (used) {
                    continue;
                }
                double mean;
                double sd;
                CHECK(gp_predict(&model, x, &mean, &sd) == GP_OK);
                double score = ei_score(mean, sd, incumbent, parameters.xi);
                CHECK(isfinite(score) && score >= 0.0);
                if (score > highest) {
                    highest = score;
                    expected_x = x;
                }
            }
            CHECK(close_enough(expected_x, result.observations[step].x));
        }
        CHECK(measurements.calls == budgets[run]);
        gp_free(&model);

        UCBParameters ucb = {parameters.initial_points, parameters.candidate_points, 2.0, parameters.gp};
        SearchResult other = {0};
        Measurements ucb_measurements = {0};
        Objective ucb_objective;
        objective_init_custom(&ucb_objective, budgets[run], measure, &ucb_measurements);
        CHECK(ucb_search(&ucb_objective, 0.0, 2.0, ucb, &other) == SEARCH_OK);
        size_t initial = result.count < parameters.initial_points ? result.count : parameters.initial_points;
        for (size_t i = 0; i < initial; i++) {
            CHECK(result.observations[i].x == other.observations[i].x);
            CHECK(result.observations[i].value == other.observations[i].value);
        }
        CHECK(ucb_measurements.calls == measurements.calls);
        search_result_free(&other);
        search_result_free(&result);
    }

    Objective objective;
    SearchResult result = {0};
    objective_init(&objective, 5);
    parameters.xi = -1.0;
    CHECK(ei_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(objective.evaluations == 0);
    parameters.xi = 0.0;
    parameters.candidate_points = SIZE_MAX;
    CHECK(ei_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_ALLOCATION_FAILED);
    parameters = (EIParameters){2, 5, 0.0, {1e308, 1.0, 0.0}};
    CHECK(ei_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_MODEL_FAILED);
    CHECK(result.count == 2 && objective.evaluations == 2);
    search_result_free(&result);
    parameters = (EIParameters){2, 9, 0.0, {1.0, 1.0, 1e-10}};
    objective_init(&objective, 9);
    CHECK(ei_search(&objective, -2.0, 4.0, parameters, &result) == SEARCH_OK);
    CHECK(result.count == 9 && objective.evaluations == 9);
    CHECK(result.observations[result.best_index].x == 1.0);
    CHECK(result.observations[result.best_index].value == 1.0);
    search_result_free(&result);
    CHECK(ei_search(&objective, -2.0, 4.0, parameters, &result) == SEARCH_BUDGET_EXHAUSTED);
    return EXIT_SUCCESS;
}
