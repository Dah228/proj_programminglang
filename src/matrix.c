#include "matrix.h"

#include <stdint.h>
#include <stdlib.h>

MatrixStatus matrix_create(Matrix *matrix, size_t rows, size_t cols)
{
    if (matrix == NULL || matrix->data != NULL || rows == 0 || cols == 0) {
        return MATRIX_INVALID_ARGUMENT;
    }
    if (rows > SIZE_MAX / cols || rows * cols > SIZE_MAX / sizeof(double)) {
        return MATRIX_ALLOCATION_FAILED;
    }
    double *data = calloc(rows * cols, sizeof(*data));
    if (data == NULL) {
        return MATRIX_ALLOCATION_FAILED;
    }
    *matrix = (Matrix){rows, cols, data};
    return MATRIX_OK;
}

void matrix_free(Matrix *matrix)
{
    if (matrix != NULL) {
        free(matrix->data);
        *matrix = (Matrix){0};
    }
}
