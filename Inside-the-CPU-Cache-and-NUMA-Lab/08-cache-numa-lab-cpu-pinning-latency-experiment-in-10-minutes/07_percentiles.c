/* CPU Pinning and a Complete Latency Experiment - slide 7: percentiles: p50, p99, p99.9 and max (C version of 07_percentiles.cpp) */
/* Build: make 07_percentiles_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* ---- timing: now_ns() replaces std::chrono::steady_clock ---- */
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static double now_ns(void) {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1e9 / (double)f.QuadPart;
}
#else
#include <time.h>
static double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}
#endif

static volatile uint64_t g_sink = 0;
static void sink(uint64_t x) { g_sink = g_sink + x; }   /* keeps the result alive: the loop cannot be deleted */

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* the code under test of slide 6: 64 dependent reads at fixed seed positions; n must be a power of two */
static uint64_t work(const uint64_t *data, size_t n) {
    static uint64_t pos = 0x9E3779B97F4A7C15ULL;   /* one thread: a static local plays thread_local */
    uint64_t sum = 0;
    for (int hop = 0; hop < 64; ++hop) {
        uint64_t v = data[(size_t)((pos >> 40) & (uint64_t)(n - 1))];
        sum += v;
        pos = (pos + v) * 6364136223846793005ULL + 1442695040888963407ULL;
    }
    return sum;
}

/* the measuring loop of slide 6; C returns no vector, the caller passes the buffer and its length */
static void measure(const uint64_t *data, size_t n, double *ns, size_t count) {
    for (int i = 0; i < 1000; ++i) sink(work(data, n));
    for (size_t i = 0; i < count; ++i) {
        double t0 = now_ns();
        sink(work(data, n));
        double t1 = now_ns();
        ns[i] = t1 - t0;
    }
}

/* the same nearest rank rule as the slide, as a function, for the check below */
static double nearest_rank(const double *sorted, size_t count, double p) {
    double last = (double)(count - 1);
    return sorted[(size_t)(p * last)];
}

static double mean_of(const double *v, size_t count) {
    double total = 0.0;
    for (size_t i = 0; i < count; ++i) total += v[i];
    return total / (double)count;
}

#define SAMPLES 100000

int main(void) {
    size_t n = (size_t)1 << 20;
    /* C has no std::unique_ptr or std::vector: malloc every buffer, free each one before returning */
    uint64_t *data = malloc(n * sizeof *data);
    double *ns = malloc(SAMPLES * sizeof *ns);
    double *known = malloc(SAMPLES * sizeof *known);
    if (data == NULL || ns == NULL || known == NULL) {
        free(data); free(ns); free(known);
        printf("out of memory\n");
        return 1;
    }
    for (size_t i = 0; i < n; ++i) data[i] = i;
    measure(data, n, ns, SAMPLES);
    printf("measured, this machine (%d samples):\n", SAMPLES);

    qsort(ns, SAMPLES, sizeof ns[0], cmp_double);   /* once, O(n log n) */
    printf("p50   %.0f ns\n", nearest_rank(ns, SAMPLES, 0.50));    /* the median */
    printf("p99   %.0f ns\n", nearest_rank(ns, SAMPLES, 0.99));    /* 1 in 100 */
    printf("p99.9 %.0f ns\n", nearest_rank(ns, SAMPLES, 0.999));   /* 1 in 1000 */
    printf("max   %.0f ns\n", ns[SAMPLES - 1]);                    /* one sample */

    double mean = mean_of(ns, SAMPLES);
    printf("mean  %.0f ns: above the median, pulled up by the tail, and it names no percentile\n\n", mean);

    /* A distribution we know: 99850 calls of 1000 ns and 150 calls of 50000 ns (one slow call in about 667). */
    for (size_t i = 0; i < SAMPLES; ++i) known[i] = i < 99850 ? 1000.0 : 50000.0;
    qsort(known, SAMPLES, sizeof known[0], cmp_double);
    double k50 = nearest_rank(known, SAMPLES, 0.50), k99 = nearest_rank(known, SAMPLES, 0.99),
           k999 = nearest_rank(known, SAMPLES, 0.999);
    double kmax = known[SAMPLES - 1];
    double kmean = mean_of(known, SAMPLES);
    printf("known distribution: 99850 x 1000 ns, 150 x 50000 ns\n");
    printf("p50 %.0f  p99 %.0f  p99.9 %.0f  max %.0f  mean %.1f\n", k50, k99, k999, kmax, kmean);
    printf("the mean moved 7 percent and hides where; p99.9 says it: one call in a thousand is 50 times slower\n");

    bool ok = k50 == 1000.0 && k99 == 1000.0 && k999 == 50000.0 && kmax == 50000.0;
    printf(ok ? "check passed\n" : "CHECK FAILED: the percentiles of the known distribution are wrong\n");
    free(known);
    free(ns);
    free(data);
    return ok ? 0 : 1;
}
