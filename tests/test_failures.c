#include "linalg.h"
#include "test_support.h"

#include <float.h>
#include <string.h>

int main(void)
{
    Matrix matrix = {0};
    Matrix lower = {0};
    Matrix rectangle = {0};
    CHECK(matrix_create(&matrix, 2, 2) == MATRIX_OK);
    CHECK(matrix_create(&lower, 2, 2) == MATRIX_OK);
    CHECK(matrix_create(&rectangle, 2, 3) == MATRIX_OK);
    CHECK(cholesky_factor(NULL, &lower) == LINALG_INVALID_ARGUMENT);
    CHECK(cholesky_factor(&matrix, NULL) == LINALG_INVALID_ARGUMENT);
    CHECK(cholesky_factor(&matrix, &matrix) == LINALG_INVALID_ARGUMENT);
    CHECK(cholesky_factor(&rectangle, &lower) == LINALG_INVALID_ARGUMENT);
    CHECK(cholesky_factor(&matrix, &rectangle) == LINALG_INVALID_ARGUMENT);
    Matrix empty = {0};
    CHECK(cholesky_factor(&empty, &lower) == LINALG_INVALID_ARGUMENT);

    const double indefinite[] = {1, 2, 2, 1};
    memcpy(matrix.data, indefinite, sizeof(indefinite));
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_NOT_POSITIVE_DEFINITE);
    CHECK(memcmp(matrix.data, indefinite, sizeof(indefinite)) == 0);
    const double singular[] = {1, 1, 1, 1};
    memcpy(matrix.data, singular, sizeof(singular));
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_NOT_POSITIVE_DEFINITE);
    matrix.data[0] = -1.0;
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_NOT_POSITIVE_DEFINITE);
    matrix.data[0] = 4.0;
    matrix.data[1] = 0.0;
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_INVALID_ARGUMENT);
    matrix.data[1] = NAN;
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_NONFINITE);
    matrix.data[1] = INFINITY;
    CHECK(cholesky_factor(&matrix, &lower) == LINALG_NONFINITE);

    const double overflow[] = {DBL_MIN, 1, 1, 1};
    memcpy(matrix.data, overflow, sizeof(overflow));
    /* The Schur complement can be finite and negative or overflow. */
    LinalgStatus status = cholesky_factor(&matrix, &lower);
    CHECK(status == LINALG_NOT_POSITIVE_DEFINITE || status == LINALG_NONFINITE);

    double rhs[] = {1, 2};
    double x[2];
    CHECK(solve_lower(NULL, rhs, x) == LINALG_INVALID_ARGUMENT);
    CHECK(solve_lower(&rectangle, rhs, x) == LINALG_INVALID_ARGUMENT);
    CHECK(solve_lower(&lower, NULL, x) == LINALG_INVALID_ARGUMENT);
    CHECK(solve_lower(&lower, rhs, NULL) == LINALG_INVALID_ARGUMENT);
    CHECK(solve_lower(&lower, rhs, lower.data) == LINALG_INVALID_ARGUMENT);
    CHECK(solve_lower_transpose(&empty, rhs, x) == LINALG_INVALID_ARGUMENT);
    const double diagonal[] = {1, 0, 0, 0};
    memcpy(lower.data, diagonal, sizeof(diagonal));
    CHECK(solve_lower(&lower, rhs, x) == LINALG_SINGULAR);
    CHECK(solve_lower_transpose(&lower, rhs, x) == LINALG_SINGULAR);
    lower.data[3] = 1.0;
    lower.data[2] = NAN;
    CHECK(solve_lower(&lower, rhs, x) == LINALG_NONFINITE);
    CHECK(solve_lower_transpose(&lower, rhs, x) == LINALG_NONFINITE);
    lower.data[2] = 0.0;
    rhs[1] = INFINITY;
    CHECK(solve_lower(&lower, rhs, x) == LINALG_NONFINITE);
    CHECK(solve_lower_transpose(&lower, rhs, x) == LINALG_NONFINITE);
    rhs[1] = DBL_MAX;
    lower.data[3] = DBL_MIN;
    CHECK(solve_lower(&lower, rhs, x) == LINALG_NONFINITE);
    CHECK(solve_lower_transpose(&lower, rhs, x) == LINALG_NONFINITE);

    matrix_free(&matrix);
    matrix_free(&lower);
    matrix_free(&rectangle);
    return EXIT_SUCCESS;
}
