#include "ucb.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

double ucb_score(double mean, double stddev, double kappa)
{
    if (!isfinite(mean) || !isfinite(stddev) || stddev < 0.0 ||
        !isfinite(kappa) || kappa < 0.0) {
        return NAN;
    }
    double score = mean + kappa * stddev;
    return isfinite(score) ? score : NAN;
}

static double candidate_point(double lower, double upper, size_t index, size_t count)
{
    if (count > 1 && index == 0) {
        return lower;
    }
    if (count > 1 && index == count - 1) {
        return upper;
    }
    double fraction = count == 1 ? 0.5 : (double)index / (double)(count - 1);
    return lower < 0.0 && upper > 0.0
               ? (1.0 - fraction) * lower + fraction * upper
               : lower + fraction * (upper - lower);
}

SearchStatus ucb_search(Objective *objective, double lower, double upper,
                        UCBParameters parameters, SearchResult *result)
{
    if (result == NULL) {
        return SEARCH_INVALID_ARGUMENT;
    }
    *result = (SearchResult){0};
    if (objective == NULL || objective->function == NULL || !isfinite(lower) || !isfinite(upper) ||
        lower >= upper || parameters.initial_points == 0 || parameters.candidate_points == 0 ||
        !isfinite(ucb_score(0.0, 1.0, parameters.kappa)) ||
        !isfinite(gp_rbf_kernel(lower, lower, parameters.gp))) {
        return SEARCH_INVALID_ARGUMENT;
    }
    if (objective->evaluations >= objective->budget) {
        return SEARCH_BUDGET_EXHAUSTED;
    }
    size_t budget = objective->budget - objective->evaluations;
    size_t candidates = parameters.candidate_points;
    if (candidates < budget) {
        return SEARCH_INVALID_ARGUMENT;
    }
    if (budget > SIZE_MAX / sizeof(*result->observations) ||
        candidates > SIZE_MAX / sizeof(GPPrediction)) {
        return SEARCH_ALLOCATION_FAILED;
    }
    GPPrediction *predictions = malloc(candidates * sizeof(*predictions));
    unsigned char *used = calloc(candidates, sizeof(*used));
    result->observations = malloc(budget * sizeof(*result->observations));
    GaussianProcess model = {0};
    SearchStatus status = SEARCH_ALLOCATION_FAILED;
    if (predictions == NULL || used == NULL || result->observations == NULL) {
        goto cleanup;
    }
    for (size_t i = 0; i < candidates; i++) {
        predictions[i].x = candidate_point(lower, upper, i, candidates);
        if (i > 0 && predictions[i].x <= predictions[i - 1].x) {
            status = SEARCH_INVALID_ARGUMENT;
            goto cleanup;
        }
    }

    size_t initial = parameters.initial_points < budget ? parameters.initial_points : budget;
    size_t initial_index = initial == 1 ? (candidates - 1) / 2 : 0;
    size_t spacing = initial == 1 ? 0 : (candidates - 1) / (initial - 1);
    size_t remainder = initial == 1 ? 0 : (candidates - 1) % (initial - 1);
    size_t accumulated = 0;
    for (size_t step = 0; step < budget; step++) {
        size_t selected = initial_index;
        if (step >= initial) {
            GPStatus fit = gp_fit(&model, result->observations, result->count, parameters.gp);
            if (fit == GP_OK) {
                fit = gp_predict_grid(&model, lower, upper, candidates, predictions);
            }
            if (fit != GP_OK) {
                status = fit == GP_ALLOCATION_FAILED ? SEARCH_ALLOCATION_FAILED : SEARCH_MODEL_FAILED;
                goto cleanup;
            }
            selected = candidates;
            double best_score = 0.0;
            for (size_t i = 0; i < candidates; i++) {
                if (used[i]) {
                    continue;
                }
                double score = ucb_score(predictions[i].mean, predictions[i].stddev, parameters.kappa);
                if (!isfinite(score)) {
                    status = SEARCH_MODEL_FAILED;
                    goto cleanup;
                }
                if (selected == candidates || score > best_score) {
                    selected = i;
                    best_score = score;
                }
            }
            if (selected == candidates) {
                status = SEARCH_CANDIDATES_EXHAUSTED;
                goto cleanup;
            }
        }
        double value;
        if (objective_evaluate(objective, predictions[selected].x, &value) != OBJECTIVE_OK) {
            status = SEARCH_EVALUATION_FAILED;
            goto cleanup;
        }
        used[selected] = 1;
        if (step == 0 || value > result->observations[result->best_index].value) {
            result->best_index = step;
        }
        result->observations[step] = (Observation){predictions[selected].x, value, value};
        result->observations[step].best_value = result->observations[result->best_index].value;
        result->count++;
        if (step + 1 < initial) {
            initial_index += spacing;
            accumulated += remainder;
            if (accumulated >= initial - 1) {
                initial_index++;
                accumulated -= initial - 1;
            }
        }
    }
    status = SEARCH_OK;

cleanup:
    gp_free(&model);
    free(predictions);
    free(used);
    return status;
}
