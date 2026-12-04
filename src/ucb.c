#include "ucb.h"
#include "bayes_internal.h"

#include <math.h>

double ucb_score(double mean, double stddev, double kappa)
{
    if (!isfinite(mean) || !isfinite(stddev) || stddev < 0.0 ||
        !isfinite(kappa) || kappa < 0.0) {
        return NAN;
    }
    double score = mean + kappa * stddev;
    return isfinite(score) ? score : NAN;
}

static double acquisition(double mean, double stddev, double best, double kappa)
{
    (void)best;
    return ucb_score(mean, stddev, kappa);
}

SearchStatus ucb_search(Objective *objective, double lower, double upper,
                        UCBParameters parameters, SearchResult *result)
{
    return bayesian_search(objective, lower, upper, parameters.initial_points,
                           parameters.candidate_points, parameters.gp, acquisition,
                           parameters.kappa, result);
}
