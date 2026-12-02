#include "linalg.h"
#include "test_support.h"

#include <string.h>

int main(void)
{
    const double a[] = {1, -2, 3, 4};
    const double b[] = {2, 3, -1, 5};
    CHECK(dot_product(NULL, NULL, 0) == 0.0);
    CHECK(dot_product(a, b, 1) == 2.0);
    CHECK(dot_product(a, b, 3) == -7.0);
    CHECK(dot_product(a, b, 4) == 13.0);

    Matrix lower = {0};
    CHECK(matrix_create(&lower, 3, 3) == MATRIX_OK);
    const double entries[] = {2, 0, 0, 6, 1, 0, -8, 5, 3};
    memcpy(lower.data, entries, sizeof(entries));
    const double rhs_lower[] = {2, 8, -1};
    const double rhs_transpose[] = {22, -3, -3};
    const double expected[] = {1, 2, -1};
    double x[3];
    CHECK(solve_lower(&lower, rhs_lower, x) == LINALG_OK);
    for (size_t i = 0; i < 3; i++) {
        CHECK(close_enough(x[i], expected[i]));
        double residual = 0.0;
        for (size_t j = 0; j <= i; j++) {
            residual += lower.data[i * 3 + j] * x[j];
        }
        CHECK(close_enough(residual, rhs_lower[i]));
    }
    CHECK(solve_lower_transpose(&lower, rhs_transpose, x) == LINALG_OK);
    for (size_t i = 0; i < 3; i++) {
        CHECK(close_enough(x[i], expected[i]));
        double residual = 0.0;
        for (size_t j = i; j < 3; j++) {
            residual += lower.data[j * 3 + i] * x[j];
        }
        CHECK(close_enough(residual, rhs_transpose[i]));
    }
    memcpy(x, rhs_lower, sizeof(x));
    CHECK(solve_lower(&lower, x, x) == LINALG_OK);
    for (size_t i = 0; i < 3; i++) {
        CHECK(close_enough(x[i], expected[i]));
    }
    memcpy(x, rhs_transpose, sizeof(x));
    CHECK(solve_lower_transpose(&lower, x, x) == LINALG_OK);
    for (size_t i = 0; i < 3; i++) {
        CHECK(close_enough(x[i], expected[i]));
    }
    /* Solve A x = b via the two triangular systems. */
    const double rhs_system[] = {44, 129, -200};
    CHECK(solve_lower(&lower, rhs_system, x) == LINALG_OK);
    CHECK(solve_lower_transpose(&lower, x, x) == LINALG_OK);
    for (size_t i = 0; i < 3; i++) {
        CHECK(close_enough(x[i], expected[i]));
    }
    matrix_free(&lower);

    CHECK(matrix_create(&lower, 1, 1) == MATRIX_OK);
    lower.data[0] = -2.0;
    double scalar = 6.0;
    CHECK(solve_lower(&lower, &scalar, &scalar) == LINALG_OK);
    CHECK(scalar == -3.0);
    CHECK(solve_lower_transpose(&lower, &scalar, &scalar) == LINALG_OK);
    CHECK(scalar == 1.5);
    matrix_free(&lower);
    return EXIT_SUCCESS;
}
