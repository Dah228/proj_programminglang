#include "ei.h"
#include "ucb.h"
#include "test_support.h"

/* Linker wrapping injects one failed allocation per run without changing the
 * production allocator. Successful and partially failed runs are freed under
 * ASan/LSan by the benchmark validation script. */
void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
static size_t fail_at, calls;
void *__wrap_malloc(size_t size)
{
    if (fail_at && ++calls == fail_at) return NULL;
    return __real_malloc(size);
}
void *__wrap_calloc(size_t count, size_t size)
{
    if (fail_at && ++calls == fail_at) return NULL;
    return __real_calloc(count,size);
}
static void inject(size_t index) { calls=0; fail_at=index; }

int main(void)
{
    Observation observations[] = {{-1,0,0},{0,1,0},{1,0,0}};
    GPParameters parameters = {0.4,1,1e-10};
    GaussianProcess model = {0};
    CHECK(gp_fit(&model,observations,3,parameters) == GP_OK);
    double *alpha = model.alpha, *x = model.x, *lower = model.lower.data;
    int completed = 0;
    for (size_t index = 1; index < 100; index++) {
        inject(index);
        GPStatus status = gp_fit(&model,observations,3,parameters);
        inject(0);
        if (status == GP_OK) { completed=1; break; }
        CHECK(status == GP_ALLOCATION_FAILED);
        CHECK(model.alpha==alpha && model.x==x && model.lower.data==lower);
        double mean,sd;
        CHECK(gp_predict(&model,0,&mean,&sd) == GP_OK && mean > 0.99);
    }
    CHECK(completed);
    double mean = 123, sd = 456;
    inject(1);
    GPStatus status = gp_predict(&model,0,&mean,&sd);
    inject(0);
    CHECK(status == GP_ALLOCATION_FAILED && mean==123 && sd==456);
    GPPrediction predictions[3] = {{123,456,789}};
    inject(1);
    status = gp_predict_grid(&model,-1,1,3,predictions);
    inject(0);
    CHECK(status == GP_ALLOCATION_FAILED && predictions[0].mean==456);
    gp_free(&model);

    for (size_t strategy=0; strategy<4; strategy++) {
        completed=0;
        for (size_t index=1; index<100; index++) {
            Objective objective;
            objective_init(&objective,6);
            SearchResult result = {0};
            inject(index);
            SearchStatus search;
            if (strategy==0) search=grid_search(&objective,-2,4,&result);
            else if (strategy==1) search=random_search(&objective,-2,4,42,&result);
            else if (strategy==2) search=ucb_search(&objective,-2,4,(UCBParameters){3,31,2,parameters},&result);
            else search=ei_search(&objective,-2,4,(EIParameters){3,31,0.01,parameters},&result);
            inject(0);
            size_t count = result.count;
            CHECK(count <= 6 && count == objective.evaluations);
            search_result_free(&result);
            search_result_free(&result);
            CHECK(result.observations == NULL && result.count == 0);
            if (search == SEARCH_OK) { CHECK(count==6); completed=1; break; }
            CHECK(search == SEARCH_ALLOCATION_FAILED);
        }
        CHECK(completed);
    }
    return EXIT_SUCCESS;
}
