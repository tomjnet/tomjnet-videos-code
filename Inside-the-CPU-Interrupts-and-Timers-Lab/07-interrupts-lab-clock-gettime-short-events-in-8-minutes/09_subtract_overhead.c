/* clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 9: subtract the overhead, keep min and median (C version of 09_subtract_overhead.cpp) */
/* Build: make 09_subtract_overhead_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* ---- timing: now_ns, the C twin of steady_clock::now ---- */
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
static void sink(uint64_t x) { g_sink = g_sink + x; }   /* keeps the result alive: the event cannot be deleted */

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static uint64_t g_x = 88172645463325252ULL;
static void event(void) {                        /* 64 xorshift steps: about 100 ns */
    uint64_t x = g_x;
    for (int i = 0; i < 64; ++i) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; }
    g_x = x;
    sink(x);
}

static double median_of_empty_pairs(void) {      /* the cost of the measurement itself */
    enum { kGaps = 10001 };
    static double gaps[kGaps];
    for (int i = 0; i < kGaps; ++i) {
        double t0 = now_ns();
        double t1 = now_ns();
        gaps[i] = t1 - t0;
    }
    qsort(gaps, kGaps, sizeof gaps[0], cmp_double);
    return gaps[kGaps / 2];
}

int main(void) {
    for (int i = 0; i < 1000; ++i) event();      /* warm up */

    /* medium events (about 100 ns): subtract the clock, keep many */
    double overhead = median_of_empty_pairs();   /* now_ns(); now_ns(); */
    enum { kSamples = 10000 };
    double *samples = malloc(kSamples * sizeof *samples);
    if (samples == NULL) {
        printf("out of memory\n");
        return 1;
    }
    for (int i = 0; i < kSamples; ++i) {
        double t0 = now_ns();
        event();                                 /* about 100 ns */
        double t1 = now_ns();
        samples[i] = (t1 - t0) - overhead;
    }
    qsort(samples, kSamples, sizeof samples[0], cmp_double);
    double min_ns = samples[0];                  /* the best case */
    double median_ns = samples[kSamples / 2];

    double sum = 0.0;
    for (int i = 0; i < kSamples; ++i) sum += samples[i];
    const double mean_ns = sum / (double)kSamples;
    printf("overhead of an empty read pair: %g ns (this machine)\n", overhead);
    printf("event, overhead subtracted, %d samples (this machine):\n", kSamples);
    printf("  minimum %g ns   the run nothing disturbed\n", min_ns);
    printf("  median  %g ns   the typical run\n", median_ns);
    printf("  mean    %g ns   pulled up by the outliers\n", mean_ns);
    printf("  maximum %g ns   a tick, an interrupt or a migration landed inside\n", samples[kSamples - 1]);
    printf("without the subtraction the median would read %g ns\n", median_ns + overhead);
    if (overhead <= 0.0) {
        printf("an overhead of 0 ns means the clock steps in units coarser than one read (100 ns is typical in a\n"
               "virtual machine such as WSL): the samples are quantized, so trust the mean and the batch of\n"
               "slide 8 here, and take the distribution on real Linux hardware\n");
    }
    free(samples);
    return 0;
}
