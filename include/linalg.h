#ifndef LINALG_H
#define LINALG_H

#include "matrix.h"

typedef enum {
    LINALG_OK,
    LINALG_INVALID_ARGUMENT,
    LINALG_NOT_POSITIVE_DEFINITE,
    LINALG_SINGULAR,
    LINALG_NONFINITE
} LinalgStatus;

/* For count > 0, both arrays must contain at least count elements. Count 0
 * permits NULL pointers. Vector alignment is not required.
 * dot_product uses the CMake-selected backend (DOT_BACKEND=C or SSE2). */
double dot_product(const double *a, const double *b, size_t count);
double dot_product_c(const double *a, const double *b, size_t count);
#ifdef OPTIMIZER_HAVE_SSE2
/* Available in Linux x86-64 SSE2 builds. Summation order differs from C. */
double dot_product_sse2(const double *a, const double *b, size_t count);
#endif

/* Factor A = L L^T. A and L must be distinct, equally sized square matrices.
 * A must be finite and symmetric (relative tolerance 1e-12).
 * A is preserved. L's upper triangle is zero on success.
 * Output buffers may be partially written on numerical failure. */
LinalgStatus cholesky_factor(const Matrix *matrix, Matrix *lower);

/* Solve L x = b and L^T x = b using only L's lower triangle.
 * b and x must have lower->rows elements; x may equal b.
 * x must not overlap the matrix storage. */
LinalgStatus solve_lower(const Matrix *lower, const double *b, double *x);
LinalgStatus solve_lower_transpose(const Matrix *lower, const double *b, double *x);

#endif
