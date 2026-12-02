#ifndef MATRIX_H
#define MATRIX_H

#include <stddef.h>

/* Row-major storage: element (i, j) is data[i * cols + j]. */
typedef struct {
    size_t rows;
    size_t cols;
    double *data;
} Matrix;

typedef enum {
    MATRIX_OK,
    MATRIX_INVALID_ARGUMENT,
    MATRIX_ALLOCATION_FAILED
} MatrixStatus;

/* Pass a zero-initialized or freed matrix. Elements are initialized to zero. */
MatrixStatus matrix_create(Matrix *matrix, size_t rows, size_t cols);
void matrix_free(Matrix *matrix);

#endif
