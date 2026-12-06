#define _GNU_SOURCE
#include "linalg.h"
#include "test_support.h"

#ifdef OPTIMIZER_HAVE_SSE2
#include <sys/mman.h>
#include <unistd.h>
#endif

static int check_dot(const double *a, const double *b, size_t count)
{
    long double reference = 0.0L;
    long double magnitude = 0.0L;
    for (size_t i = 0; i < count; i++) {
        long double product = (long double)a[i] * (long double)b[i];
        reference += product;
        magnitude += fabsl(product);
    }
    long double tolerance = 1e-12L * fmaxl(1.0L, magnitude);
    double scalar = dot_product_c(a, b, count);
    CHECK(isfinite(scalar) && fabsl((long double)scalar - reference) <= tolerance);
    double selected = dot_product(a, b, count);
    CHECK(isfinite(selected) && fabsl((long double)selected - reference) <= tolerance);
#ifdef OPTIMIZER_HAVE_SSE2
    double vector = dot_product_sse2(a, b, count);
    CHECK(isfinite(vector) && fabsl((long double)vector - reference) <= tolerance);
    CHECK(selected == vector);
    CHECK(fabsl((long double)scalar - (long double)vector) <= 2.0L * tolerance);
#else
    CHECK(selected == scalar);
#endif
    return EXIT_SUCCESS;
}

int main(void)
{
    CHECK(dot_product(NULL, NULL, 0) == 0.0);
    CHECK(dot_product_c(NULL, NULL, 0) == 0.0);
#ifdef OPTIMIZER_HAVE_SSE2
    CHECK(dot_product_sse2(NULL, NULL, 0) == 0.0);
#endif
    _Alignas(16) double a[260];
    _Alignas(16) double b[260];
    for (size_t i = 0; i < 260; i++) {
        a[i] = (double)((int)(i % 17) - 8) / 7.0;
        b[i] = (double)((int)(i % 23) - 11) / 3.0;
    }
    const size_t lengths[] = {0, 1, 2, 3, 4, 7, 8, 15, 16, 31, 32, 257};
    for (size_t offset_a = 0; offset_a < 2; offset_a++) {
        for (size_t offset_b = 0; offset_b < 2; offset_b++) {
            for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
                CHECK(check_dot(a + offset_a, b + offset_b, lengths[i]) == EXIT_SUCCESS);
            }
        }
    }
    const double mixed_a[] = {1e12, 1.0, -1e12, -0.5, 2e-12};
    const double mixed_b[] = {1.0, -2.0, 1.0, 4.0, 3.0};
    CHECK(check_dot(mixed_a, mixed_b, 5) == EXIT_SUCCESS);

#ifdef OPTIMIZER_HAVE_SSE2
    /* Assembly loads are not instrumented by ASan. A protected page catches
     * overreads past the last double, including odd and unaligned inputs. */
    long page_size = sysconf(_SC_PAGESIZE);
    CHECK(page_size > 0);
    size_t page = (size_t)page_size;
    CHECK(page >= 8 * sizeof(double));
    void *first = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    void *second = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(first != MAP_FAILED && second != MAP_FAILED);
    CHECK(mprotect((char *)first + page, page, PROT_NONE) == 0);
    CHECK(mprotect((char *)second + page, page, PROT_NONE) == 0);
    for (size_t count = 1; count <= 8; count++) {
        double *guarded_a = (double *)((char *)first + page) - count;
        double *guarded_b = (double *)((char *)second + page) - count;
        for (size_t i = 0; i < count; i++) {
            guarded_a[i] = (double)i + 0.25;
            guarded_b[i] = -(double)i - 0.5;
        }
        CHECK(check_dot(guarded_a, guarded_b, count) == EXIT_SUCCESS);
    }
    CHECK(munmap(first, 2 * page) == 0);
    CHECK(munmap(second, 2 * page) == 0);
#endif
    return EXIT_SUCCESS;
}
