#include "linalg.h"

double dot_product_c(const double *a, const double *b, size_t count)
{
    double sum = 0.0;
    for (size_t i = 0; i < count; i++) {
        sum += a[i] * b[i];
    }
    return sum;
}

double dot_product(const double *a, const double *b, size_t count)
{
#ifdef OPTIMIZER_HAVE_SSE2
    return dot_product_sse2(a, b, count);
#else
    return dot_product_c(a, b, count);
#endif
}
