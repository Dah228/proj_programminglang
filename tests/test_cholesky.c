#include "linalg.h"
#include "test_support.h"

#include <string.h>

int main(void)
{
    const double input[] = {4, 12, -16, 12, 37, -43, -16, -43, 98};
    const double expected[] = {2, 0, 0, 6, 1, 0, -8, 5, 3};
    Matrix matrix = {0};
    Matrix lower = {0};
    CHECK(matrix_create(&matrix, 3, 3) == MATRIX_OK);
    CHECK(matrix_create(&lower, 3, 3) == MATRIX_OK);
    memcpy(matrix.data, input, sizeof(input));
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_OK);
    CHECK(memcmp(matrix.data, input, sizeof(input)) == 0);
    for (size_t i = 0; i < 9; i++) {
        CHECK(close_enough(lower.data[i], expected[i]));
    }
    for (size_t i = 0; i < 3; i++) {
        for (size_t j = 0; j < 3; j++) {
            double reconstructed = 0.0;
            for (size_t k = 0; k < 3; k++) {
                reconstructed += lower.data[i * 3 + k] * lower.data[j * 3 + k];
            }
            CHECK(close_enough(reconstructed, input[i * 3 + j]));
        }
    }
    matrix_free(&matrix);
    matrix_free(&lower);

    /* A second SPD matrix with fractional entries: A = B B^T + I. */
    CHECK(matrix_create(&matrix, 5, 5) == MATRIX_OK);
    CHECK(matrix_create(&lower, 5, 5) == MATRIX_OK);
    for (size_t i = 0; i < 5; i++) {
        for (size_t j = 0; j < 5; j++) {
            double value = i == j ? 1.0 : 0.0;
            for (size_t k = 0; k < 5; k++) {
                double a = 1.0 / (double)(i + k + 1);
                double b = 1.0 / (double)(j + k + 1);
                value += a * b;
            }
            matrix.data[i * 5 + j] = value;
        }
    }
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_OK);
    for (size_t i = 0; i < 5; i++) {
        CHECK(lower.data[i * 5 + i] > 0.0);
        for (size_t j = 0; j < 5; j++) {
            double reconstructed = 0.0;
            for (size_t k = 0; k < 5; k++) {
                reconstructed += lower.data[i * 5 + k] * lower.data[j * 5 + k];
            }
            CHECK(close_enough(reconstructed, matrix.data[i * 5 + j]));
            if (j > i) {
                CHECK(lower.data[i * 5 + j] == 0.0);
            }
        }
    }
    matrix_free(&matrix);
    matrix_free(&lower);

    CHECK(matrix_create(&matrix, 1, 1) == MATRIX_OK);
    CHECK(matrix_create(&lower, 1, 1) == MATRIX_OK);
    matrix.data[0] = 9.0;
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_OK);
    CHECK(lower.data[0] == 3.0);
    matrix_free(&matrix);
    matrix_free(&lower);
    return EXIT_SUCCESS;
}
