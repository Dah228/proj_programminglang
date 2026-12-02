#ifndef TEST_SUPPORT_H
#define TEST_SUPPORT_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
        return EXIT_FAILURE; \
    } \
} while (0)

static inline int close_enough(double actual, double expected)
{
    return isfinite(actual) && fabs(actual - expected) <= 1e-12 * fmax(1.0, fabs(expected));
}

#endif
