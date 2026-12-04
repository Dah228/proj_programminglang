#include "gp.h"
#include "test_support.h"

#include <float.h>
#include <stdint.h>

int main(void)
{
    GaussianProcess model = {0};
    GPParameters parameters = {1.0, 2.0, 0.0};
    Observation samples[] = {{0.0, 1.0, 0.0}, {sqrt(2.0 * log(2.0)), 2.0, 0.0}};
    double mean = 42.0;
    double stddev = 42.0;
    CHECK(gp_predict(&model, 0.0, &mean, &stddev) == GP_INVALID_ARGUMENT);
    CHECK(gp_fit(&model, samples, 2, parameters) == GP_OK);
    for (size_t i = 0; i < 2; i++) {
        CHECK(gp_predict(&model, samples[i].x, &mean, &stddev) == GP_OK);
        CHECK(close_enough(mean, samples[i].value));
        CHECK(stddev < 1e-7);
    }
    /* At the midpoint k = [q,q], q = 2 * 2^(-1/4).
     * alpha = [0,1]; k^T K^-1 k = 2 q^2 / 3. */
    double midpoint = samples[1].x / 2.0;
    double q = 2.0 * pow(2.0, -0.25);
    CHECK(gp_predict(&model, midpoint, &mean, &stddev) == GP_OK);
    CHECK(close_enough(mean, q));
    CHECK(close_enough(stddev * stddev, 2.0 - 2.0 * q * q / 3.0));
    CHECK(gp_predict(&model, 1e6, &mean, &stddev) == GP_OK);
    CHECK(mean == 0.0 && close_enough(stddev, sqrt(2.0)));

    GPPrediction predictions[5];
    CHECK(gp_predict_grid(&model, -1.0, 3.0, 5, predictions) == GP_OK);
    for (size_t i = 0; i < 5; i++) {
        CHECK(predictions[i].x == -1.0 + (double)i);
        CHECK(gp_predict(&model, predictions[i].x, &mean, &stddev) == GP_OK);
        CHECK(close_enough(predictions[i].mean, mean));
        CHECK(close_enough(predictions[i].stddev, stddev));
        CHECK(predictions[i].stddev >= 0.0 && predictions[i].stddev <= sqrt(2.0) + 1e-12);
    }
    CHECK(gp_predict_grid(&model, -DBL_MAX, DBL_MAX, 1, predictions) == GP_OK);
    CHECK(predictions[0].x == 0.0);
    CHECK(gp_predict_grid(&model, -DBL_MAX, DBL_MAX, 3, predictions) == GP_OK);
    CHECK(predictions[0].x == -DBL_MAX && predictions[1].x == 0.0 && predictions[2].x == DBL_MAX);
    CHECK(gp_predict_grid(&model, 1.0, 1.0, 5, predictions) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict_grid(&model, 2.0, 1.0, 5, predictions) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict_grid(&model, NAN, 1.0, 5, predictions) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict_grid(&model, 0.0, INFINITY, 5, predictions) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict_grid(&model, 0.0, 1.0, 0, predictions) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict_grid(&model, 0.0, 1.0, SIZE_MAX, predictions) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict_grid(&model, 0.0, 1.0, 5, NULL) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict(NULL, 0.0, &mean, &stddev) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict(&model, NAN, &mean, &stddev) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict(&model, 0.0, NULL, &stddev) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict(&model, 0.0, &mean, NULL) == GP_INVALID_ARGUMENT);
    CHECK(gp_predict(&model, 0.0, &mean, &mean) == GP_INVALID_ARGUMENT);
    /* Roundoff-sized negative variance is clamped, a large negative one fails. */
    double original_diagonal = model.lower.data[0];
    model.lower.data[0] = 0.01;
    mean = 42.0;
    stddev = 42.0;
    CHECK(gp_predict(&model, 0.0, &mean, &stddev) == GP_NUMERICAL_ERROR);
    CHECK(mean == 42.0 && stddev == 42.0);
    model.lower.data[0] = original_diagonal;
    gp_free(&model);

    Observation one[] = {{1.0, 3.0, 0.0}};
    parameters = (GPParameters){1.0, 1.0, 1.0};
    CHECK(gp_fit(&model, one, 1, parameters) == GP_OK);
    CHECK(gp_predict(&model, 1.0, &mean, &stddev) == GP_OK);
    CHECK(close_enough(mean, 1.5) && close_enough(stddev * stddev, 0.5));
    parameters.jitter = 0.0;
    CHECK(gp_fit(&model, one, 1, parameters) == GP_OK);
    model.lower.data[0] = nextafter(1.0, 0.0);
    CHECK(gp_predict(&model, 1.0, &mean, &stddev) == GP_OK);
    CHECK(close_enough(mean, 3.0) && stddev == 0.0);
    gp_free(&model);

    /* Prediction-grid density does not consume any objective evaluations. */
    Objective objective;
    objective_init(&objective, 5);
    SearchResult result = {0};
    CHECK(grid_search(&objective, -2.0, 4.0, &result) == SEARCH_OK);
    parameters = (GPParameters){1.5, 1.0, 1e-10};
    CHECK(gp_fit(&model, result.observations, result.count, parameters) == GP_OK);
    GPPrediction dense[201];
    CHECK(gp_predict_grid(&model, -2.0, 4.0, 201, dense) == GP_OK);
    CHECK(objective.evaluations == 5);
    for (size_t i = 0; i < result.count; i++) {
        CHECK(gp_predict(&model, result.observations[i].x, &mean, &stddev) == GP_OK);
        CHECK(fabs(mean - result.observations[i].value) < 1e-7);
        CHECK(stddev < 2e-5);
    }
    gp_free(&model);
    search_result_free(&result);
    return EXIT_SUCCESS;
}
