/* clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 6: the same measurement with steady_clock (C version of 06_steady_clock_cost.cpp) */
/* Build: make 06_steady_clock_cost_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* ---- timing harness: the C twin of bench_ns and sink ---- */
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
static double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}
#endif

static volatile uint64_t g_sink = 0;
static void sink(uint64_t x) { g_sink = g_sink + x; }   /* keeps the result alive: the loop cannot be deleted */

typedef struct { double min_ns; double median_ns; } BenchResult;

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* warm up, repeat, keep the minimum and the median; at most 64 repeats */
static BenchResult bench_ns(void (*f)(void *), void *ctx, int warmup, int repeats) {
    double samples[64];
    if (repeats > 64) repeats = 64;
    for (int i = 0; i < warmup; ++i) f(ctx);
    for (int i = 0; i < repeats; ++i) {
        double t0 = now_ns();
        f(ctx);
        samples[i] = now_ns() - t0;
    }
    qsort(samples, (size_t)repeats, sizeof samples[0], cmp_double);
    BenchResult r = { samples[0], samples[repeats / 2] };
    return r;
}

enum { kCalls = 1000000 };

/* the monotonic clock: C has no steady_clock type, now_ns is CLOCK_MONOTONIC on Linux, QPC on Windows */
static void million_monotonic(void *ctx) {
    (void)ctx;
    for (int i = 0; i < kCalls; ++i) {
        double t = now_ns();                     /* same vDSO path on Linux */
        sink((uint64_t)t);
    }
}

/* the wall clock: C11 timespec_get(TIME_UTC), CLOCK_REALTIME on Linux, the twin of system_clock */
static void million_wall(void *ctx) {
    (void)ctx;
    for (int i = 0; i < kCalls; ++i) {
        struct timespec ts;
        timespec_get(&ts, TIME_UTC);
        sink((uint64_t)ts.tv_nsec);
    }
}

int main(void) {
    BenchResult r = bench_ns(million_monotonic, NULL, 3, 21);
    double per_call_ns = r.median_ns / kCalls;   /* close to slide 5 */

    BenchResult w = bench_ns(million_wall, NULL, 3, 21);

    printf("cost of one read, one million calls per run (this machine):\n");
    printf("  now_ns (monotonic)       median %g ns, best run %g ns\n", per_call_ns, r.min_ns / kCalls);
    printf("  timespec_get (wall)      median %g ns, best run %g ns\n", w.median_ns / kCalls, w.min_ns / kCalls);
    /* C has no is_steady flag and no high_resolution_clock: the choice of clock is the whole contract */
    printf("now_ns is steady by construction (CLOCK_MONOTONIC or QueryPerformanceCounter),"
           " timespec_get(TIME_UTC) is the wall clock and can jump\n");
    printf("C has no high_resolution_clock alias: for intervals, read a monotonic clock\n");
    return 0;
}
