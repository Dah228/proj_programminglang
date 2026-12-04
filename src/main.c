#include "search.h"
#include "gp.h"
#include "csv.h"

#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(FILE *stream, const char *program)
{
    fprintf(stream,
            "Usage: %s --lower NUMBER --upper NUMBER --budget INTEGER\n"
            "Maximize f(x) = 1 - (x - 1)^2 using a uniform grid.\n"
            "Visit points from left to right, including both endpoints.\n"
            "With budget 1, measure only the midpoint.\n"
            "  --lower NUMBER    Finite lower bound\n"
            "  --upper NUMBER    Finite upper bound, greater than lower\n"
            "  --budget INTEGER  Positive maximum number of evaluations\n"
            "  --fit-gp          Fit a zero-mean RBF GP to the observations\n"
            "  --length-scale N  Positive RBF length scale (default 1; enables GP fit)\n"
            "  --kernel-variance N  Positive RBF variance (default 1; enables GP fit)\n"
            "                    GP fitting uses diagonal jitter 1e-10\n"
            "  --prediction-csv PATH  Write x,mean,stddev (enables GP fit)\n"
            "  --prediction-points N  Prediction grid size (default 201)\n"
            "  --observations-csv PATH  Write measured x,value\n"
            "  --help            Show this help\n",
            program);
}

static int parse_double(const char *text, double *value)
{
    char *end;
    errno = 0;
    double parsed = strtod(text, &end);
    if (text == end || *end != '\0' || errno == ERANGE || !isfinite(parsed)) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int parse_budget(const char *text, size_t *value)
{
    size_t parsed = 0;
    if (*text == '\0') {
        return 0;
    }
    for (const char *p = text; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') {
            return 0;
        }
        size_t digit = (size_t)(*p - '0');
        if (parsed > (SIZE_MAX - digit) / 10) {
            return 0;
        }
        parsed = parsed * 10 + digit;
    }
    if (parsed == 0) {
        return 0;
    }
    *value = parsed;
    return 1;
}

static int write_outputs(const SearchResult *result, const GaussianProcess *model,
                          const char *prediction_path, const char *observations_path,
                          double lower, double upper, size_t prediction_points)
{
    if (prediction_path != NULL) {
        if (prediction_points > SIZE_MAX / sizeof(GPPrediction)) {
            fprintf(stderr, "Error: prediction grid is too large.\n");
            return 0;
        }
        GPPrediction *predictions = malloc(prediction_points * sizeof(*predictions));
        if (predictions == NULL) {
            fprintf(stderr, "Error: cannot allocate prediction grid.\n");
            return 0;
        }
        GPStatus status = gp_predict_grid(model, lower, upper, prediction_points, predictions);
        if (status != GP_OK) {
            fprintf(stderr, "Error: GP prediction failed.\n");
            free(predictions);
            return 0;
        }
        int written = csv_write_predictions(prediction_path, predictions, prediction_points);
        free(predictions);
        if (!written) {
            fprintf(stderr, "Error: cannot write prediction CSV '%s'.\n", prediction_path);
            return 0;
        }
    }
    if (observations_path != NULL &&
        !csv_write_observations(observations_path, result->observations, result->count)) {
        fprintf(stderr, "Error: cannot write observations CSV '%s'.\n", observations_path);
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    double lower = 0.0;
    double upper = 0.0;
    size_t budget = 0;
    int have_lower = 0;
    int have_upper = 0;
    int have_budget = 0;
    int fit_gp = 0;
    int have_length_scale = 0;
    int have_kernel_variance = 0;
    GPParameters parameters = {1.0, 1.0, 1e-10};
    const char *prediction_path = NULL;
    const char *observations_path = NULL;
    size_t prediction_points = 201;
    int have_prediction_points = 0;

    for (int i = 1; i < argc; i++) {
        const char *option = argv[i];
        if (strcmp(option, "--help") == 0) {
            print_usage(stdout, argv[0]);
            return EXIT_SUCCESS;
        }
        if (strcmp(option, "--fit-gp") == 0) {
            fit_gp = 1;
            continue;
        }
        if (strcmp(option, "--lower") != 0 && strcmp(option, "--upper") != 0 &&
            strcmp(option, "--budget") != 0 && strcmp(option, "--length-scale") != 0 &&
            strcmp(option, "--kernel-variance") != 0 && strcmp(option, "--prediction-csv") != 0 &&
            strcmp(option, "--observations-csv") != 0 && strcmp(option, "--prediction-points") != 0) {
            fprintf(stderr, "Error: unknown option '%s'.\n", option);
            return EXIT_FAILURE;
        }
        if (i + 1 >= argc) {
            fprintf(stderr, "Error: missing value for %s.\n", option);
            return EXIT_FAILURE;
        }
        const char *value = argv[++i];
        if (strcmp(option, "--prediction-csv") == 0 || strcmp(option, "--observations-csv") == 0) {
            int is_prediction = strcmp(option, "--prediction-csv") == 0;
            const char **path = is_prediction ? &prediction_path : &observations_path;
            if (*path != NULL || *value == '\0') {
                fprintf(stderr, "Error: %s requires one nonempty path.\n", option);
                return EXIT_FAILURE;
            }
            *path = value;
            if (is_prediction) {
                fit_gp = 1;
            }
        } else if (strcmp(option, "--prediction-points") == 0) {
            if (have_prediction_points || !parse_budget(value, &prediction_points)) {
                fprintf(stderr, "Error: --prediction-points requires one positive integer.\n");
                return EXIT_FAILURE;
            }
            have_prediction_points = 1;
        } else if (strcmp(option, "--lower") == 0) {
            if (have_lower || !parse_double(value, &lower)) {
                fprintf(stderr, "Error: --lower requires one finite number.\n");
                return EXIT_FAILURE;
            }
            have_lower = 1;
        } else if (strcmp(option, "--upper") == 0) {
            if (have_upper || !parse_double(value, &upper)) {
                fprintf(stderr, "Error: --upper requires one finite number.\n");
                return EXIT_FAILURE;
            }
            have_upper = 1;
        } else if (strcmp(option, "--budget") == 0) {
            if (have_budget || !parse_budget(value, &budget)) {
                fprintf(stderr, "Error: --budget requires one positive integer within size_t range.\n");
                return EXIT_FAILURE;
            }
            have_budget = 1;
        } else {
            int is_scale = strcmp(option, "--length-scale") == 0;
            int *have_option = is_scale ? &have_length_scale : &have_kernel_variance;
            double *parameter = is_scale ? &parameters.length_scale : &parameters.kernel_variance;
            if (*have_option || !parse_double(value, parameter) || *parameter <= 0.0) {
                fprintf(stderr, "Error: %s requires one positive finite number.\n", option);
                return EXIT_FAILURE;
            }
            *have_option = 1;
            fit_gp = 1;
        }
    }

    if (!have_lower || !have_upper || !have_budget) {
        fprintf(stderr, "Error: --lower, --upper and --budget are required.\n");
        print_usage(stderr, argv[0]);
        return EXIT_FAILURE;
    }
    if (lower >= upper) {
        fprintf(stderr, "Error: --lower must be less than --upper.\n");
        return EXIT_FAILURE;
    }
    if (have_prediction_points && prediction_path == NULL) {
        fprintf(stderr, "Error: --prediction-points requires --prediction-csv.\n");
        return EXIT_FAILURE;
    }
    if (prediction_path != NULL && observations_path != NULL &&
        strcmp(prediction_path, observations_path) == 0) {
        fprintf(stderr, "Error: prediction and observation CSV paths must differ.\n");
        return EXIT_FAILURE;
    }

    Objective objective;
    objective_init(&objective, budget);
    SearchResult result = {0};
    SearchStatus status = grid_search(&objective, lower, upper, &result);
    if (status != SEARCH_OK) {
        if (status == SEARCH_ALLOCATION_FAILED) {
            fprintf(stderr, "Error: cannot allocate observations for this budget.\n");
        } else {
            fprintf(stderr, "Error: grid search failed (objective result is not finite).\n");
        }
        search_result_free(&result);
        return EXIT_FAILURE;
    }

    GaussianProcess model = {0};
    if (fit_gp) {
        GPStatus fit_status = gp_fit(&model, result.observations, result.count, parameters);
        if (fit_status != GP_OK) {
            fprintf(stderr, "Error: GP fit failed (%s).\n",
                    fit_status == GP_ALLOCATION_FAILED ? "insufficient memory" : "numerical error");
            search_result_free(&result);
            return EXIT_FAILURE;
        }
    }
    if (!write_outputs(&result, &model, prediction_path, observations_path,
                       lower, upper, prediction_points)) {
        gp_free(&model);
        search_result_free(&result);
        return EXIT_FAILURE;
    }
    Observation best = result.observations[result.best_index];
    printf("objective=parabola\nstrategy=grid\nx=%.17g\nvalue=%.17g\nevaluations=%zu\nbudget=%zu\n",
           best.x, best.value, objective.evaluations, objective.budget);
    if (fit_gp) {
        printf("gp_observations=%zu\ngp_length_scale=%.17g\ngp_kernel_variance=%.17g\n",
               model.count, model.parameters.length_scale, model.parameters.kernel_variance);
    }
    gp_free(&model);
    search_result_free(&result);
    return EXIT_SUCCESS;
}
