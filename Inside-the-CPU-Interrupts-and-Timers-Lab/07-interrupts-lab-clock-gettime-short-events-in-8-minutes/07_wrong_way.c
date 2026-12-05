/* clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 7: the wrong way: one read pair, one tiny event (C version of 07_wrong_way.cpp) */
/* Build: make 07_wrong_way_c */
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
static void sink(uint64_t x) { g_sink = g_sink + x; }   /* keeps the result alive: the step cannot be deleted */

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static double median(double *v, size_t n) {
    qsort(v, n, sizeof v[0], cmp_double);
    return v[n / 2];
}

static double mean(const double *v, size_t n) {
    double s = 0.0;
    for (size_t i = 0; i < n; ++i) s += v[i];
    return s / (double)n;
}

/* the lambda of the C++ version: a function on a pointer to the state */
static void step(uint64_t *x) {                  /* xorshift: ~1 ns */
    *x ^= *x << 13; *x ^= *x >> 7; *x ^= *x << 17;
}

int main(void) {
    /* WRONG: two clock reads around an event of about 1 ns */
    uint64_t x = 88172645463325252ULL;

    double t0 = now_ns();
    step(&x);                                    /* the event */
    double t1 = now_ns();
    double one_ns = t1 - t0;
    /* reads 20 to 40 ns: that is the clock, not the event */

    printf("one read pair around one xorshift step: %g ns (this machine, cold)\n", one_ns);

    /* the proof: the same pair around one step, around two steps and around nothing at all */
    enum { kSamples = 100001 };
    double *with_event = malloc(kSamples * sizeof *with_event);
    double *with_two = malloc(kSamples * sizeof *with_two);
    double *with_nothing = malloc(kSamples * sizeof *with_nothing);
    if (with_event == NULL || with_two == NULL || with_nothing == NULL) {
        printf("out of memory\n");
        free(with_event); free(with_two); free(with_nothing);
        return 1;
    }
    for (size_t i = 0; i < kSamples; ++i) {
        double a = now_ns();
        step(&x);
        double b = now_ns();
        with_event[i] = b - a;
        a = now_ns();
        step(&x);
        step(&x);
        b = now_ns();
        with_two[i] = b - a;
        a = now_ns();
        b = now_ns();
        with_nothing[i] = b - a;
    }
    sink(x);
    printf("%d read pairs of each kind (this machine):\n", kSamples);
    /* mean first: median sorts the array in place */
    double m1 = mean(with_event, kSamples), m2 = mean(with_two, kSamples), m0 = mean(with_nothing, kSamples);
    printf("  around one step:  mean %g ns, median %g ns\n", m1, median(with_event, kSamples));
    printf("  around two steps: mean %g ns, median %g ns\n", m2, median(with_two, kSamples));
    printf("  around nothing:   mean %g ns, median %g ns\n", m0, median(with_nothing, kSamples));
    printf("the three rows are the clock: the event is lost below the floor, so batch it (slide 8)\n");
    printf("medians of 0 or 100 ns mean the clock steps in 100 ns units (typical in a virtual machine\n"
           "such as WSL, and on Windows): one more reason a single read pair cannot see 1 ns\n");
    free(with_event);
    free(with_two);
    free(with_nothing);
    return 0;
}
