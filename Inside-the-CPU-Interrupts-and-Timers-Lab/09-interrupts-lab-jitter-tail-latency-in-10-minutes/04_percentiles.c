/* Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 4: percentiles from samples (C version of 04_percentiles.cpp) */
/* Build: make 04_percentiles_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* nearest rank on sorted samples: O(1) per percentile after one sort */
static double percentile(const double *sorted, size_t n, double p) {
    size_t rank = (size_t)ceil(p / 100.0 * (double)n);
    return sorted[rank == 0 ? 0 : rank - 1];
}

/* a run of n samples in microseconds: `slow` of them took 1000 us, the rest 5 us.
   C has no std::vector: the caller owns the buffer and passes its length */
static void make_run(double *v, size_t n, size_t slow) {
    for (size_t i = 0; i < n; ++i) v[i] = 5.0;
    for (size_t i = 0; i < slow; ++i) v[(i * 37 + 11) % n] = 1000.0;   /* scattered, not sorted */
}

int main(void) {
    enum { N = 1000 };
    static double us[N], a[N], b[N], both[2 * N];

    make_run(us, N, 10);                         /* the example of the slide: 990 at 5 us, 10 at 1000 us */
    double sum = 0.0;
    for (size_t i = 0; i < N; ++i) sum += us[i];
    double mean = sum / (double)N;

    qsort(us, N, sizeof us[0], cmp_double);      /* O(n log n), once */
    double p50    = percentile(us, N, 50.0);     /* the typical case */
    double p99    = percentile(us, N, 99.0);     /* 1 in 100 is slower */
    double p999   = percentile(us, N, 99.9);     /* 1 in 1000: the tail */
    double jitter = us[N - 1] - us[0];           /* max minus min */

    printf("1000 samples: 990 at 5 us, 10 at 1000 us\n");
    printf("  average %g us   (no sample ever took this long, or this short)\n", mean);
    printf("  p50     %g us\n", p50);
    printf("  p99     %g us   (990 samples are at or under it)\n", p99);
    printf("  p99.9   %g us   (decided by very few points: take more samples)\n", p999);
    printf("  max     %g us,  jitter (max - min) %g us\n", us[N - 1], jitter);

    /* percentiles do not average: merge the samples and compute again */
    make_run(a, N, 0);                           /* a quiet run */
    make_run(b, N, 30);                          /* a run with 3 percent slow samples */
    memcpy(both, a, sizeof a);
    memcpy(both + N, b, sizeof b);
    qsort(a, N, sizeof a[0], cmp_double);
    qsort(b, N, sizeof b[0], cmp_double);
    qsort(both, 2 * N, sizeof both[0], cmp_double);
    double pa = percentile(a, N, 99.0);
    double pb = percentile(b, N, 99.0);
    double merged = percentile(both, 2 * N, 99.0);
    printf("\ntwo runs: p99 of A = %g us, p99 of B = %g us\n", pa, pb);
    printf("  mean of the two p99 values: %g us   (wrong)\n", (pa + pb) / 2.0);
    printf("  p99 of the merged samples : %g us   (right)\n", merged);

    int ok = p50 == 5.0 && p99 == 5.0 && p999 == 1000.0 && merged == 1000.0;
    printf(ok ? "\ncheck: PASS\n" : "\ncheck: FAIL\n");
    return ok ? 0 : 1;
}
