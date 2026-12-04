#ifndef EI_H
#define EI_H

#include "gp.h"

typedef struct {
    size_t initial_points;
    size_t candidate_points;
    /* Nonnegative improvement margin, in objective-value units. */
    double xi;
    GPParameters gp;
} EIParameters;

/* Expected improvement for maximization:
 * delta = mean - best - xi; EI = delta Phi(delta/sd) + sd phi(delta/sd).
 * At sd == 0 return max(delta, 0), the deterministic limit.
 * Return NAN for invalid arguments or unrepresentable arithmetic. */
double ei_score(double mean, double stddev, double best, double xi);

/* Same initial candidate indices, budget accounting and no-repeat policy as
 * UCB. Fit GP before each adaptive measurement, then maximize EI relative to
 * the best measured value. Retain the leftmost candidate on ties.
 * Pass an empty result and free it even after failure. */
SearchStatus ei_search(Objective *objective, double lower, double upper,
                       EIParameters parameters, SearchResult *result);

#endif
