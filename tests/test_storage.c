#include "matrix.h"
#include "test_support.h"

#include <stdint.h>

int main(void)
{
    Matrix matrix = {0};
    CHECK(matrix_create(&matrix, 2, 3) == MATRIX_OK);
    CHECK(matrix.rows == 2 && matrix.cols == 3 && matrix.data != NULL);
    for (size_t i = 0; i < 6; i++) {
        CHECK(matrix.data[i] == 0.0);
        matrix.data[i] = (double)i;
    }
    CHECK(matrix.data[1 * matrix.cols + 2] == 5.0);
    double *original = matrix.data;
    CHECK(matrix_create(&matrix, 3, 3) == MATRIX_INVALID_ARGUMENT);
    CHECK(matrix.data == original && matrix.rows == 2 && matrix.cols == 3);
    matrix_free(&matrix);
    CHECK(matrix.data == NULL && matrix.rows == 0 && matrix.cols == 0);
    matrix_free(&matrix);
    matrix_free(NULL);
    CHECK(matrix_create(NULL, 2, 2) == MATRIX_INVALID_ARGUMENT);
    CHECK(matrix_create(&matrix, 0, 3) == MATRIX_INVALID_ARGUMENT);
    CHECK(matrix_create(&matrix, 3, 0) == MATRIX_INVALID_ARGUMENT);
    CHECK(matrix_create(&matrix, SIZE_MAX, 2) == MATRIX_ALLOCATION_FAILED);
    CHECK(matrix_create(&matrix, SIZE_MAX / sizeof(double) + 1, 1) == MATRIX_ALLOCATION_FAILED);
    CHECK(matrix.data == NULL && matrix.rows == 0 && matrix.cols == 0);
    CHECK(matrix_create(&matrix, 1, 1) == MATRIX_OK);
    matrix_free(&matrix);
    return EXIT_SUCCESS;
}
