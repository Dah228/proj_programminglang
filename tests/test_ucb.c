#include "ucb.h"
#include "test_support.h"

#include <float.h>
#include <stdint.h>

typedef struct {
    size_t calls;
    double x[32];
    int fail;
} Measurements;

static int measure(double x, double *value, void *context)
{
    Measurements *measurements = context;
    measurements->x[measurements->calls++] = x;
    *value = 3.0 - (x - 0.37) * (x - 0.37);
    return !measurements->fail;
}

static int zero_function(double x, double *value, void *context)
{
    (void)x;
    (void)context;
    *value = 0.0;
    return 1;
}

int main(void)
{
    CHECK(ucb_score(1.0, 0.5, 2.0) == 2.0);
    CHECK(ucb_score(-3.0, 0.0, 2.0) == -3.0);
    CHECK(ucb_score(1.0, 0.5, 0.0) == 1.0);
    CHECK(isnan(ucb_score(NAN, 1.0, 2.0)));
    CHECK(isnan(ucb_score(1.0, -1.0, 2.0)));
    CHECK(isnan(ucb_score(1.0, 1.0, -1.0)));
    CHECK(isnan(ucb_score(1.0, INFINITY, 2.0)));
    CHECK(isnan(ucb_score(1.0, DBL_MAX, DBL_MAX)));

    UCBParameters parameters = {3, 41, 2.0, {0.5, 1.0, 1e-10}};
    const size_t budgets[] = {1, 2, 3, 7, 9};
    for (size_t run = 0; run < sizeof(budgets) / sizeof(budgets[0]); run++) {
        Objective objective;
        Measurements measurements = {0};
        objective_init_custom(&objective, budgets[run], measure, &measurements);
        SearchResult result = {0};
        CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_OK);
        CHECK(result.count == budgets[run] && objective.evaluations == budgets[run]);
        CHECK(measurements.calls == budgets[run]);
        double best = -DBL_MAX;
        for (size_t i = 0; i < result.count; i++) {
            CHECK(result.observations[i].x == measurements.x[i]);
            CHECK(result.observations[i].x >= 0.0 && result.observations[i].x <= 2.0);
            double x = measurements.x[i];
            CHECK(close_enough(result.observations[i].value, 3.0 - (x - 0.37) * (x - 0.37)));
            for (size_t j = 0; j < i; j++) {
                CHECK(result.observations[j].x != x);
            }
            best = fmax(best, result.observations[i].value);
            CHECK(result.observations[i].best_value == best);
        }
        CHECK(result.observations[result.best_index].value == best);
        if (result.count == 1) {
            CHECK(result.observations[0].x == 1.0);
        } else {
            CHECK(result.observations[0].x == 0.0);
            CHECK(result.observations[result.count == 2 ? 1 : 2].x == 2.0);
        }
        /* Independently enumerate unused candidates for every adaptive step. */
        GaussianProcess model = {0};
        for (size_t step = parameters.initial_points; step < result.count; step++) {
            CHECK(gp_fit(&model, result.observations, step, parameters.gp) == GP_OK);
            double selected_score = -DBL_MAX;
            double selected_x = -1.0;
            for (size_t i = 0; i < parameters.candidate_points; i++) {
                double x = 2.0 * (double)i / (double)(parameters.candidate_points - 1);
                int used = 0;
                for (size_t j = 0; j < step; j++) {
                    if (fabs(x - result.observations[j].x) < 1e-14) {
                        used = 1;
                    }
                }
                if (used) {
                    continue;
                }
                double mean;
                double sd;
                CHECK(gp_predict(&model, x, &mean, &sd) == GP_OK);
                double score = mean + parameters.kappa * sd;
                if (score > selected_score) {
                    selected_score = score;
                    selected_x = x;
                }
            }
            CHECK(close_enough(selected_x, result.observations[step].x));
        }
        CHECK(measurements.calls == budgets[run] && objective.evaluations == budgets[run]);
        gp_free(&model);
        search_result_free(&result);
    }

    Objective objective;
    SearchResult result = {0};
    parameters = (UCBParameters){1, 5, 0.0, {1.0, 1.0, 1e-10}};
    objective_init_custom(&objective, 3, zero_function, NULL);
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_OK);
    CHECK(result.observations[0].x == 1.0);
    CHECK(result.observations[1].x == 0.0 && result.observations[2].x == 0.5);
    CHECK(result.best_index == 0);
    search_result_free(&result);
    parameters = (UCBParameters){2, 9, 2.0, {1.0, 1.0, 1e-10}};
    objective_init(&objective, 9);
    CHECK(ucb_search(&objective, -2.0, 4.0, parameters, &result) == SEARCH_OK);
    CHECK(result.count == 9 && objective.evaluations == 9);
    CHECK(result.observations[result.best_index].x == 1.0);
    CHECK(result.observations[result.best_index].value == 1.0);
    for (size_t i = 0; i < 9; i++) {
        for (size_t j = 0; j < i; j++) {
            CHECK(result.observations[i].x != result.observations[j].x);
        }
    }
    search_result_free(&result);
    /* A larger candidate grid changes neither the requested measurement count
     * nor the initial measurements for this nested grid. */
    parameters.candidate_points = 81;
    objective_init(&objective, 9);
    CHECK(ucb_search(&objective, -2.0, 4.0, parameters, &result) == SEARCH_OK);
    CHECK(result.count == 9 && objective.evaluations == 9);
    CHECK(result.observations[0].x == -2.0 && result.observations[1].x == 4.0);
    search_result_free(&result);

    parameters = (UCBParameters){1, 1, 0.0, {1.0, 1.0, 1e-10}};
    objective_init(&objective, 1);
    CHECK(ucb_search(&objective, -2.0, 4.0, parameters, &result) == SEARCH_OK);
    CHECK(result.count == 1 && result.observations[0].x == 1.0);
    search_result_free(&result);
    CHECK(ucb_search(&objective, -2.0, 4.0, parameters, &result) == SEARCH_BUDGET_EXHAUSTED);
    objective_init(&objective, 2);
    CHECK(ucb_search(&objective, -2.0, 4.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(objective.evaluations == 0);
    parameters.candidate_points = 3;
    CHECK(ucb_search(NULL, 0.0, 2.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, NULL) == SEARCH_INVALID_ARGUMENT);
    CHECK(ucb_search(&objective, 2.0, 0.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(ucb_search(&objective, NAN, 2.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(ucb_search(&objective, 1.0, nextafter(1.0, 2.0), parameters, &result) == SEARCH_INVALID_ARGUMENT);
    CHECK(objective.evaluations == 0);
    search_result_free(&result);
    parameters.initial_points = 0;
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    parameters.initial_points = 1;
    parameters.kappa = -1.0;
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    parameters.kappa = 2.0;
    parameters.gp.length_scale = 0.0;
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    parameters.gp.length_scale = 1.0;
    parameters.candidate_points = SIZE_MAX;
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_ALLOCATION_FAILED);

    parameters = (UCBParameters){2, 3, 2.0, {1e308, 1.0, 0.0}};
    objective_init(&objective, 3);
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_MODEL_FAILED);
    CHECK(result.count == 2 && objective.evaluations == 2);
    search_result_free(&result);
    Measurements failed = {0};
    failed.fail = 1;
    parameters.gp = (GPParameters){1.0, 1.0, 1e-10};
    objective_init_custom(&objective, 3, measure, &failed);
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_EVALUATION_FAILED);
    CHECK(result.count == 0 && objective.evaluations == 1 && failed.calls == 1);
    search_result_free(&result);
    objective_init_custom(&objective, 3, NULL, NULL);
    double value = 42.0;
    CHECK(objective_evaluate(&objective, 1.0, &value) == OBJECTIVE_INVALID_ARGUMENT);
    CHECK(value == 42.0 && objective.evaluations == 0);
    CHECK(ucb_search(&objective, 0.0, 2.0, parameters, &result) == SEARCH_INVALID_ARGUMENT);
    return EXIT_SUCCESS;
}
