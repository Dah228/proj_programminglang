#include "ei.h"
#include "bayes_internal.h"

#include <math.h>

double ei_score(double mean, double stddev, double best, double xi)
{
    if (!isfinite(mean) || !isfinite(stddev) || stddev < 0.0 ||
        !isfinite(best) || !isfinite(xi) || xi < 0.0) {
        return NAN;
    }
    double delta = mean - best - xi;
    if (!isfinite(delta)) {
        return NAN;
    }
    if (stddev == 0.0) {
        return fmax(delta, 0.0);
    }
    double z = delta / stddev;
    if (!isfinite(z)) {
        return fmax(delta, 0.0);
    }
    /* erfc preserves small probabilities in the negative Gaussian tail. */
    double cdf = 0.5 * erfc(-z / sqrt(2.0));
    double density = 0.39894228040143267794 * exp(-0.5 * z * z);
    double improvement = delta * cdf + stddev * density;
    return isfinite(improvement) ? fmax(improvement, 0.0) : NAN;
}

SearchStatus ei_search(Objective *objective, double lower, double upper,
                       EIParameters parameters, SearchResult *result)
{
    return bayesian_search(objective, lower, upper, parameters.initial_points,
                           parameters.candidate_points, parameters.gp, ei_score,
                           parameters.xi, result);
}
