#include "search.h"
#include "gp.h"
#include "csv.h"
#include "ucb.h"
#include "ei.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(FILE *stream, const char *program)
{
    fprintf(stream,
            "Usage: %s --lower NUMBER --upper NUMBER --budget INTEGER\n"
            "Maximize a built-in benchmark or manually measured values.\n"
            "Grid visits both endpoints from left to right (budget 1: midpoint).\n"
            "  --lower NUMBER    Finite lower bound\n"
            "  --upper NUMBER    Finite upper bound, greater than lower\n"
            "  --budget INTEGER  Positive maximum number of evaluations\n"
            "  --objective NAME  parabola (default), narrow or multimodal\n"
            "                    All built-in global maxima lie in [-2, 4]\n"
            "  --strategy NAME   grid (default), random, ucb or ei\n"
            "  --seed INTEGER    Random seed, uint64 including 0 (default 0)\n"
            "  --initial-points N  Initial UCB/EI measurements (default 3, capped by budget)\n"
            "  --candidate-points N  UCB/EI grid size (default 201, at least budget)\n"
            "  --ucb-kappa N     Nonnegative exploration weight (default 2)\n"
            "  --ei-xi N         Nonnegative improvement margin (default 0)\n"
            "  --manual          Read finite function values from stdin\n"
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

static int parse_seed(const char *text, uint64_t *value)
{
    uint64_t parsed = 0;
    if (*text == '\0') {
        return 0;
    }
    for (const char *p = text; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') {
            return 0;
        }
        uint64_t digit = (uint64_t)(*p - '0');
        if (parsed > (UINT64_MAX - digit) / 10) {
            return 0;
        }
        parsed = parsed * 10 + digit;
    }
    *value = parsed;
    return 1;
}

static int measure_manual(double x, double *value, void *context)
{
    (void)context;
    char line[256];
    for (;;) {
        fprintf(stderr, "f(%.17g) = ", x);
        fflush(stderr);
        if (fgets(line, sizeof(line), stdin) == NULL) {
            return 0;
        }
        if (strchr(line, '\n') == NULL && !feof(stdin)) {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {
            }
            fprintf(stderr, "Enter one finite number.\n");
            continue;
        }
        char *end;
        errno = 0;
        double parsed = strtod(line, &end);
        int have_number = end != line;
        while (isspace((unsigned char)*end)) {
            end++;
        }
        if (have_number && *end == '\0' && errno != ERANGE && isfinite(parsed)) {
            *value = parsed;
            return 1;
        }
        fprintf(stderr, "Enter one finite number.\n");
    }
}

static const char *search_error(SearchStatus status)
{
    switch (status) {
    case SEARCH_ALLOCATION_FAILED: return "cannot allocate search buffers";
    case SEARCH_INVALID_ARGUMENT: return "invalid search parameters or candidate grid";
    case SEARCH_BUDGET_EXHAUSTED: return "measurement budget exhausted";
    case SEARCH_MODEL_FAILED: return "GP fit, prediction or acquisition failed";
    case SEARCH_CANDIDATES_EXHAUSTED: return "no unmeasured candidates remain";
    case SEARCH_EVALUATION_FAILED: return "objective measurement failed or was not finite";
    default: return "unknown search error";
    }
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
    const char *strategy = "grid";
    int have_strategy = 0;
    int manual = 0;
    int have_initial_points = 0;
    int have_candidate_points = 0;
    int have_kappa = 0;
    int have_xi = 0;
    double xi = 0.0;
    const ObjectiveDefinition *definition = objective_lookup("parabola");
    int have_objective = 0;
    uint64_t seed = 0;
    int have_seed = 0;
    UCBParameters ucb = {3, 201, 2.0, {1.0, 1.0, 1e-10}};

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
        if (strcmp(option, "--manual") == 0) {
            manual = 1;
            continue;
        }
        if (strcmp(option, "--lower") != 0 && strcmp(option, "--upper") != 0 &&
            strcmp(option, "--budget") != 0 && strcmp(option, "--length-scale") != 0 &&
            strcmp(option, "--kernel-variance") != 0 && strcmp(option, "--prediction-csv") != 0 &&
            strcmp(option, "--observations-csv") != 0 && strcmp(option, "--prediction-points") != 0 &&
            strcmp(option, "--strategy") != 0 && strcmp(option, "--initial-points") != 0 &&
            strcmp(option, "--candidate-points") != 0 && strcmp(option, "--ucb-kappa") != 0 &&
            strcmp(option, "--ei-xi") != 0 && strcmp(option, "--seed") != 0 &&
            strcmp(option, "--objective") != 0) {
            fprintf(stderr, "Error: unknown option '%s'.\n", option);
            return EXIT_FAILURE;
        }
        if (i + 1 >= argc) {
            fprintf(stderr, "Error: missing value for %s.\n", option);
            return EXIT_FAILURE;
        }
        const char *value = argv[++i];
        if (strcmp(option, "--objective") == 0) {
            const ObjectiveDefinition *selected = objective_lookup(value);
            if (have_objective || selected == NULL) {
                fprintf(stderr, "Error: --objective requires one of parabola, narrow or multimodal.\n");
                return EXIT_FAILURE;
            }
            definition = selected;
            have_objective = 1;
        } else if (strcmp(option, "--seed") == 0) {
            if (have_seed || !parse_seed(value, &seed)) {
                fprintf(stderr, "Error: --seed requires one integer in uint64 range, including 0.\n");
                return EXIT_FAILURE;
            }
            have_seed = 1;
        } else if (strcmp(option, "--strategy") == 0) {
            if (have_strategy || (strcmp(value, "grid") != 0 && strcmp(value, "ucb") != 0 &&
                                  strcmp(value, "ei") != 0 && strcmp(value, "random") != 0)) {
                fprintf(stderr, "Error: --strategy requires one of grid, random, ucb or ei.\n");
                return EXIT_FAILURE;
            }
            strategy = value;
            have_strategy = 1;
        } else if (strcmp(option, "--initial-points") == 0 || strcmp(option, "--candidate-points") == 0) {
            int is_initial = strcmp(option, "--initial-points") == 0;
            int *have = is_initial ? &have_initial_points : &have_candidate_points;
            size_t *count = is_initial ? &ucb.initial_points : &ucb.candidate_points;
            if (*have || !parse_budget(value, count)) {
                fprintf(stderr, "Error: %s requires one positive integer.\n", option);
                return EXIT_FAILURE;
            }
            *have = 1;
        } else if (strcmp(option, "--ei-xi") == 0) {
            if (have_xi || !parse_double(value, &xi) || xi < 0.0) {
                fprintf(stderr, "Error: --ei-xi requires one nonnegative finite number.\n");
                return EXIT_FAILURE;
            }
            have_xi = 1;
        } else if (strcmp(option, "--ucb-kappa") == 0) {
            if (have_kappa || !parse_double(value, &ucb.kappa) || ucb.kappa < 0.0) {
                fprintf(stderr, "Error: --ucb-kappa requires one nonnegative finite number.\n");
                return EXIT_FAILURE;
            }
            have_kappa = 1;
        } else if (strcmp(option, "--prediction-csv") == 0 || strcmp(option, "--observations-csv") == 0) {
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
    int use_ucb = strcmp(strategy, "ucb") == 0;
    int use_ei = strcmp(strategy, "ei") == 0;
    int use_random = strcmp(strategy, "random") == 0;
    if (have_seed && !use_random) {
        fprintf(stderr, "Error: --seed requires --strategy random.\n");
        return EXIT_FAILURE;
    }
    if (manual && have_objective) {
        fprintf(stderr, "Error: --manual and --objective cannot be combined.\n");
        return EXIT_FAILURE;
    }
    if (!use_ucb && !use_ei && (have_initial_points || have_candidate_points)) {
        fprintf(stderr, "Error: candidate and initial points require --strategy ucb or ei.\n");
        return EXIT_FAILURE;
    }
    if ((have_kappa && !use_ucb) || (have_xi && !use_ei)) {
        fprintf(stderr, "Error: --ucb-kappa requires ucb; --ei-xi requires ei.\n");
        return EXIT_FAILURE;
    }
    if ((use_ucb || use_ei) && ucb.candidate_points < budget) {
        fprintf(stderr, "Error: --candidate-points must be at least --budget.\n");
        return EXIT_FAILURE;
    }

    Objective objective;
    if (manual) {
        objective_init_custom(&objective, budget, measure_manual, NULL);
    } else {
        objective_init_custom(&objective, budget, definition->function, NULL);
    }
    SearchResult result = {0};
    ucb.gp = parameters;
    SearchStatus status;
    if (use_ei) {
        EIParameters ei = {ucb.initial_points, ucb.candidate_points, xi, parameters};
        status = ei_search(&objective, lower, upper, ei, &result);
    } else if (use_ucb) {
        status = ucb_search(&objective, lower, upper, ucb, &result);
    } else if (use_random) {
        status = random_search(&objective, lower, upper, seed, &result);
    } else {
        status = grid_search(&objective, lower, upper, &result);
    }
    if (status != SEARCH_OK) {
        fprintf(stderr, "Error: %s.\n", search_error(status));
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
    printf("objective=%s\nstrategy=%s\nx=%.17g\nvalue=%.17g\nevaluations=%zu\nbudget=%zu\n",
           manual ? "manual" : definition->name, strategy, best.x, best.value,
           objective.evaluations, objective.budget);
    if (use_random) {
        printf("seed=%" PRIu64 "\n", seed);
    }
    if (fit_gp) {
        printf("gp_observations=%zu\ngp_length_scale=%.17g\ngp_kernel_variance=%.17g\n",
               model.count, model.parameters.length_scale, model.parameters.kernel_variance);
    }
    gp_free(&model);
    search_result_free(&result);
    return EXIT_SUCCESS;
}
