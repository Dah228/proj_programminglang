#include "csv.h"

#include <math.h>
#include <stdio.h>

int csv_write_predictions(const char *path, const GPPrediction *predictions, size_t count)
{
    if (path == NULL || *path == '\0' || predictions == NULL || count == 0) {
        return 0;
    }
    for (size_t i = 0; i < count; i++) {
        if (!isfinite(predictions[i].x) || !isfinite(predictions[i].mean) ||
            !isfinite(predictions[i].stddev) || predictions[i].stddev < 0.0) {
            return 0;
        }
    }
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        return 0;
    }
    int ok = fprintf(file, "x,mean,stddev\n") >= 0;
    for (size_t i = 0; ok && i < count; i++) {
        ok = fprintf(file, "%.17g,%.17g,%.17g\n", predictions[i].x,
                     predictions[i].mean, predictions[i].stddev) >= 0;
    }
    int closed = fclose(file) == 0;
    return ok && closed;
}

int csv_write_observations(const char *path, const Observation *observations, size_t count)
{
    if (path == NULL || *path == '\0' || observations == NULL || count == 0) {
        return 0;
    }
    for (size_t i = 0; i < count; i++) {
        if (!isfinite(observations[i].x) || !isfinite(observations[i].value)) {
            return 0;
        }
    }
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        return 0;
    }
    int ok = fprintf(file, "x,value\n") >= 0;
    for (size_t i = 0; ok && i < count; i++) {
        ok = fprintf(file, "%.17g,%.17g\n", observations[i].x, observations[i].value) >= 0;
    }
    int closed = fclose(file) == 0;
    return ok && closed;
}
