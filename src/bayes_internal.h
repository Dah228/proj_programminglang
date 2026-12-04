#ifndef BAYES_INTERNAL_H
#define BAYES_INTERNAL_H

#include "gp.h"

typedef double (*AcquisitionFunction)(double mean, double stddev, double best, double exploration);

/* Shared measurement loop: identical initialization, budget and exclusions. */
SearchStatus bayesian_search(Objective *objective, double lower, double upper,
                             size_t initial_points, size_t candidate_points,
                             GPParameters gp, AcquisitionFunction acquisition,
                             double exploration, SearchResult *result);

#endif
