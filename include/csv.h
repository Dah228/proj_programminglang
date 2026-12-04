#ifndef CSV_H
#define CSV_H

#include "gp.h"

/* Return 1 on success, 0 on invalid arguments or I/O failure.
 * Existing output files are overwritten. */
int csv_write_predictions(const char *path, const GPPrediction *predictions, size_t count);
int csv_write_observations(const char *path, const Observation *observations, size_t count);

#endif
