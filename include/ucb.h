#ifndef UCB_H
#define UCB_H

#include "gp.h"

typedef struct {
    size_t initial_points;
    size_t candidate_points;
    /* Acquisition = predicted mean + kappa * predicted standard deviation. */
    double kappa;
    GPParameters gp;
} UCBParameters;

/* Return NAN for invalid or overflowing acquisition values. */
double ucb_score(double mean, double stddev, double kappa);

/* Use the remaining objective budget. Initial points are evenly distributed
 * over candidate indices, from left to right, capped by the remaining budget.
 * One initial point uses the central candidate (left on an even grid).
 * Fit GP before each adaptive measurement; choose the largest UCB among unused
 * candidates, retaining the leftmost on ties. The grid must have at least as
 * many distinct coordinates as the remaining budget. Only measurements call
 * the objective. Pass an empty result and free it even after failure. */
SearchStatus ucb_search(Objective *objective, double lower, double upper,
                        UCBParameters parameters, SearchResult *result);

#endif
