#define _POSIX_C_SOURCE 200809L
#include "gp.h"
#include "linalg.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { TRAINING = 24, PREDICTIONS = 401 };
static volatile double sink;

static double now(void)
{
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)value.tv_sec + 1e-9 * (double)value.tv_nsec;
}

static void row(const char *workload, size_t sample, size_t iterations,
                double start, double checksum)
{
    double seconds = now() - start;
    sink = checksum;
    printf("%s,%zu,%zu,%.17g,%.17g,%.17g\n", workload, sample,
           iterations, seconds, seconds * 1e9 / (double)iterations, checksum);
}

static int benchmark_dot(FILE *accuracy, size_t count, size_t iterations, size_t samples)
{
    double a[4096], b[4096];
    long double reference = 0.0L, magnitude = 0.0L;
    for (size_t i = 0; i < count; i++) {
        a[i] = (double)((int)(i % 31) - 15) / 17.0;
        b[i] = (double)((int)(i % 23) - 11) / 13.0;
        long double product = (long double)a[i] * b[i];
        reference += product;
        magnitude += fabsl(product);
    }
    double result = dot_product(a, b, count);
    if (!isfinite(result) || fabsl((long double)result-reference) > 1e-12L*fmaxl(1,magnitude)) {
        fprintf(stderr, "Dot accuracy check failed for length %zu\n", count);
        return 0;
    }
    fprintf(accuracy, "dot,%zu,0,%.17g,0\n", count, result);
    for (size_t i = 0; i < 32; i++) sink = dot_product(a,b,count);
    char name[32];
    snprintf(name, sizeof(name), "dot_%zu", count);
    for (size_t sample = 1; sample <= samples; sample++) {
        double checksum = 0.0;
        double start = now();
        for (size_t i = 0; i < iterations; i++) checksum += dot_product(a,b,count);
        row(name, sample, iterations, start, checksum);
    }
    return 1;
}

static int full_prediction(const Observation *observations, GPPrediction *predictions)
{
    GaussianProcess model = {0};
    GPStatus status = gp_fit(&model, observations, TRAINING, (GPParameters){0.4,1,1e-10});
    if (status == GP_OK) status = gp_predict_grid(&model,-2,4,PREDICTIONS,predictions);
    gp_free(&model);
    return status == GP_OK;
}

static int benchmark_gp(FILE *accuracy, size_t iterations, size_t samples)
{
    Observation observations[TRAINING];
    GPPrediction predictions[PREDICTIONS];
    for (size_t i = 0; i < TRAINING; i++) {
        double fraction = (double)i / (TRAINING-1);
        double x = (1-fraction)*-2.0 + fraction*4.0;
        observations[i] = (Observation){x,1.0/(1.0+x*x)+0.1*x,0};
    }
    if (!full_prediction(observations,predictions)) return 0;
    for (size_t i = 0; i < PREDICTIONS; i++) {
        if (!isfinite(predictions[i].mean) || !isfinite(predictions[i].stddev) || predictions[i].stddev < 0) return 0;
        fprintf(accuracy,"gp,%zu,%.17g,%.17g,%.17g\n",i,
                predictions[i].x,predictions[i].mean,predictions[i].stddev);
    }
    for (size_t i = 0; i < 3; i++) if (!full_prediction(observations,predictions)) return 0;
    for (size_t sample = 1; sample <= samples; sample++) {
        double checksum = 0.0;
        double start = now();
        for (size_t i = 0; i < iterations; i++) {
            if (!full_prediction(observations,predictions)) return 0;
            for (size_t j = 0; j < PREDICTIONS; j++) checksum += predictions[j].mean+predictions[j].stddev;
        }
        row("gp_fit_predict_24x401",sample,iterations,start,checksum);
    }
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3 || (argc == 3 && strcmp(argv[2],"--quick") != 0)) {
        fprintf(stderr,"Usage: %s accuracy.csv [--quick]\n",argv[0]);
        return EXIT_FAILURE;
    }
    FILE *accuracy = fopen(argv[1],"w");
    if (accuracy == NULL) { perror("accuracy CSV"); return EXIT_FAILURE; }
    int quick = argc == 3;
    size_t samples = quick ? 1 : 7;
    puts("workload,sample,iterations,seconds,ns_per_iteration,checksum");
    fprintf(accuracy,"kind,index,x,value,stddev\n");
    int ok = benchmark_dot(accuracy,257,quick ? 10 : 200000,samples) &&
             benchmark_dot(accuracy,4096,quick ? 10 : 20000,samples) &&
             benchmark_gp(accuracy,quick ? 1 : 20,samples);
    if (ferror(accuracy)) ok = 0;
    if (fclose(accuracy) != 0) ok = 0;
    if (fflush(stdout) != 0 || ferror(stdout)) ok = 0;
    if (!ok) fprintf(stderr,"Benchmark or output failed\n");
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
