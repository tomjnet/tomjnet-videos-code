/* clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 5: the cost of one call, per clock (C version of 05_clock_cost.cpp) */
/* Build: make 05_clock_cost_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* CLOCK_MONOTONIC_RAW */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>

#if defined(__linux__)
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ---- timing harness: the C twin of bench_ns and sink ---- */
static double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}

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

/* the lambda of the C++ version: the clock id travels in the context pointer */
static void million_reads(void *ctx) {
    clockid_t id = *(clockid_t *)ctx;
    struct timespec ts = {0};
    for (int i = 0; i < kCalls; ++i) {
        clock_gettime(id, &ts);          /* vDSO: no system call */
        sink((uint64_t)ts.tv_nsec);
    }
}

/* cost of one call: a million calls, divided by a million */
static double cost_ns(clockid_t id) {
    BenchResult r = bench_ns(million_reads, &id, 3, 21);
    return r.median_ns / kCalls;         /* typical: 15 to 30 ns */
}
#endif

int main(void) {
#if defined(__linux__)
    FILE *f = fopen("/sys/devices/system/clocksource/clocksource0/current_clocksource", "r");
    char source[128];
    if (f != NULL && fgets(source, sizeof source, f) != NULL) {
        source[strcspn(source, "\n")] = '\0';
        printf("current clocksource: %s\n", source);
    } else {
        printf("current clocksource: not readable here (on real hardware: usually tsc)\n");
    }
    if (f != NULL) fclose(f);

    printf("cost of one clock_gettime call, median of 21 runs of one million calls (this machine):\n");
    printf("  CLOCK_REALTIME      %g ns\n", cost_ns(CLOCK_REALTIME));
    printf("  CLOCK_MONOTONIC     %g ns\n", cost_ns(CLOCK_MONOTONIC));
    printf("  CLOCK_MONOTONIC_RAW %g ns\n", cost_ns(CLOCK_MONOTONIC_RAW));
    printf("tens of ns: the vDSO answered in user mode. Hundreds of ns: a real system call,\n"
           "which means the clocksource is not the TSC or the kernel is old\n");
#else
    printf("this sample needs Linux: the cost of one clock_gettime call for CLOCK_REALTIME,\n"
           "CLOCK_MONOTONIC and CLOCK_MONOTONIC_RAW; 06_steady_clock_cost is the portable version\n");
#endif
    return 0;
}
