#include "search.h"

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

int main(int argc, char **argv)
{
    double lower = 0.0;
    double upper = 0.0;
    size_t budget = 0;
    int have_lower = 0;
    int have_upper = 0;
    int have_budget = 0;

    for (int i = 1; i < argc; i++) {
        const char *option = argv[i];
        if (strcmp(option, "--help") == 0) {
            print_usage(stdout, argv[0]);
            return EXIT_SUCCESS;
        }
        if (strcmp(option, "--lower") != 0 && strcmp(option, "--upper") != 0 &&
            strcmp(option, "--budget") != 0) {
            fprintf(stderr, "Error: unknown option '%s'.\n", option);
            return EXIT_FAILURE;
        }
        if (i + 1 >= argc) {
            fprintf(stderr, "Error: missing value for %s.\n", option);
            return EXIT_FAILURE;
        }
        const char *value = argv[++i];
        if (strcmp(option, "--lower") == 0) {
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
        } else {
            if (have_budget || !parse_budget(value, &budget)) {
                fprintf(stderr, "Error: --budget requires one positive integer within size_t range.\n");
                return EXIT_FAILURE;
            }
            have_budget = 1;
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

    Observation best = result.observations[result.best_index];
    printf("objective=parabola\nstrategy=grid\nx=%.17g\nvalue=%.17g\nevaluations=%zu\nbudget=%zu\n",
           best.x, best.value, objective.evaluations, objective.budget);
    search_result_free(&result);
    return EXIT_SUCCESS;
}
