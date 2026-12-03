#include "gp.h"
#include "test_support.h"

#include <float.h>
#include <stdint.h>

int main(void)
{
    GPParameters parameters = {1.0, 2.0, 0.0};
    double separation = sqrt(2.0 * log(2.0));
    CHECK(close_enough(gp_rbf_kernel(0.0, 0.0, parameters), 2.0));
    CHECK(close_enough(gp_rbf_kernel(0.0, separation, parameters), 1.0));
    CHECK(gp_rbf_kernel(separation, 0.0, parameters) ==
          gp_rbf_kernel(0.0, separation, parameters));
    CHECK(gp_rbf_kernel(DBL_MAX, -DBL_MAX, parameters) == 0.0);
    GPParameters large_scale = {DBL_MAX, 1.0, 0.0};
    CHECK(close_enough(gp_rbf_kernel(DBL_MAX, -DBL_MAX, large_scale), exp(-2.0)));
    CHECK(gp_rbf_kernel(DBL_MAX, DBL_MAX, large_scale) == 1.0);
    CHECK(isnan(gp_rbf_kernel(NAN, 0.0, parameters)));
    CHECK(isnan(gp_rbf_kernel(0.0, INFINITY, parameters)));

    Observation observations[] = {{0.0, 1.0, 0.0}, {separation, 2.0, 0.0}};
    GaussianProcess model = {0};
    CHECK(gp_fit(&model, observations, 2, parameters) == GP_OK);
    CHECK(model.count == 2 && model.lower.rows == 2);
    /* K = [[2, 1], [1, 2]], y = [1, 2], so alpha = [0, 1]. */
    CHECK(close_enough(model.alpha[0], 0.0));
    CHECK(close_enough(model.alpha[1], 1.0));
    CHECK(close_enough(model.lower.data[0], sqrt(2.0)));
    CHECK(close_enough(model.lower.data[2], 1.0 / sqrt(2.0)));
    CHECK(close_enough(model.lower.data[3], sqrt(1.5)));
    CHECK(model.lower.data[1] == 0.0);
    CHECK(observations[0].value == 1.0 && observations[1].value == 2.0);
    observations[0].x = 5.0;
    CHECK(model.x[0] == 0.0);
    observations[0].x = 0.0;

    parameters.jitter = 0.25;
    CHECK(gp_fit(&model, observations, 2, parameters) == GP_OK);
    CHECK(close_enough(model.alpha[0], 4.0 / 65.0));
    CHECK(close_enough(model.alpha[1], 56.0 / 65.0));
    for (size_t i = 0; i < 2; i++) {
        double reconstructed_y = 0.0;
        for (size_t j = 0; j < 2; j++) {
            double covariance = gp_rbf_kernel(observations[i].x, observations[j].x, parameters);
            if (i == j) {
                covariance += parameters.jitter;
            }
            reconstructed_y += covariance * model.alpha[j];
        }
        CHECK(close_enough(reconstructed_y, observations[i].value));
    }

    /* A failed refit preserves all previously fitted buffers and values. */
    double *previous_alpha = model.alpha;
    double *previous_x = model.x;
    double *previous_lower = model.lower.data;
    double previous_value = model.alpha[0];
    Observation repeated[] = {{1.0, 2.0, 0.0}, {1.0, 2.0, 0.0}};
    parameters.kernel_variance = 1.0;
    parameters.jitter = 0.0;
    CHECK(gp_fit(&model, repeated, 2, parameters) == GP_NUMERICAL_ERROR);
    CHECK(model.alpha == previous_alpha && model.x == previous_x && model.lower.data == previous_lower);
    CHECK(model.alpha[0] == previous_value && model.parameters.jitter == 0.25);
    CHECK(gp_fit(&model, observations, SIZE_MAX, parameters) == GP_ALLOCATION_FAILED);
    CHECK(gp_fit(NULL, observations, 2, parameters) == GP_INVALID_ARGUMENT);
    CHECK(gp_fit(&model, NULL, 2, parameters) == GP_INVALID_ARGUMENT);
    CHECK(gp_fit(&model, observations, 0, parameters) == GP_INVALID_ARGUMENT);
    observations[0].value = INFINITY;
    CHECK(gp_fit(&model, observations, 2, parameters) == GP_INVALID_ARGUMENT);
    observations[0].value = 1.0;
    observations[0].x = NAN;
    CHECK(gp_fit(&model, observations, 2, parameters) == GP_INVALID_ARGUMENT);
    observations[0].x = 0.0;

    const GPParameters invalid[] = {
        {0.0, 1.0, 0.0}, {-1.0, 1.0, 0.0}, {INFINITY, 1.0, 0.0},
        {1.0, 0.0, 0.0}, {1.0, -1.0, 0.0}, {1.0, NAN, 0.0},
        {1.0, 1.0, -1.0}, {1.0, 1.0, INFINITY}
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        CHECK(isnan(gp_rbf_kernel(0.0, 1.0, invalid[i])));
        CHECK(gp_fit(&model, observations, 2, invalid[i]) == GP_INVALID_ARGUMENT);
    }
    CHECK(model.alpha == previous_alpha && model.alpha[0] == previous_value);

    parameters.jitter = 1e-10;
    CHECK(gp_fit(&model, repeated, 2, parameters) == GP_OK);
    CHECK(isfinite(model.alpha[0]) && isfinite(model.alpha[1]));
    CHECK(close_enough((2.0 + parameters.jitter) * (model.alpha[0] + model.alpha[1]), 4.0));
    CHECK(gp_fit(&model, observations, 1, parameters) == GP_OK);
    CHECK(model.count == 1 && close_enough(model.alpha[0], 1.0 / (1.0 + parameters.jitter)));

    GPParameters overflow = {1.0, DBL_MAX, DBL_MAX};
    CHECK(gp_fit(&model, observations, 1, overflow) == GP_NUMERICAL_ERROR);
    CHECK(model.count == 1 && model.parameters.kernel_variance == 1.0);
    gp_free(&model);
    CHECK(model.count == 0 && model.alpha == NULL && model.x == NULL && model.lower.data == NULL);
    gp_free(&model);
    gp_free(NULL);
    return EXIT_SUCCESS;
}
