/* clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 8: the right way: batching (C version of 08_batching.cpp) */
/* Build: make 08_batching_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdint.h>
#include <stdio.h>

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
static void sink(uint64_t x) { g_sink = g_sink + x; }   /* keeps the result alive: the loop cannot be deleted */

/* the lambda of the C++ version: a function on a pointer to the state */
static void step(uint64_t *x) {                  /* xorshift: ~1 ns */
    *x ^= *x << 13; *x ^= *x >> 7; *x ^= *x << 17;
}

int main(void) {
    uint64_t x = 88172645463325252ULL;

    /* RIGHT: one pair of reads around many events */
    enum { kBatch = 1000000 };
    double t0 = now_ns();
    for (int i = 0; i < kBatch; ++i) step(&x);   /* 1M events */
    double t1 = now_ns();
    sink(x);                                     /* keep the work */
    /* clock cost is paid once, then divided by 1M */
    double per_event_ns = (t1 - t0) / kBatch;

    printf("first batch of %d steps: %g ns per step (this machine)\n", kBatch, per_event_ns);

    /* repeat the batch and keep the best run, then make the event one step longer: the change is visible */
    double best_one = 1e18;
    double best_two = 1e18;
    for (int run = 0; run < 21; ++run) {
        double a = now_ns();
        for (int i = 0; i < kBatch; ++i) step(&x);
        double b = now_ns();
        sink(x);
        if ((b - a) / kBatch < best_one) best_one = (b - a) / kBatch;
        a = now_ns();
        for (int i = 0; i < kBatch; ++i) { step(&x); step(&x); }
        b = now_ns();
        sink(x);
        if ((b - a) / kBatch < best_two) best_two = (b - a) / kBatch;
    }
    printf("best of 21 batches, event = one step:  %g ns per event\n", best_one);
    printf("best of 21 batches, event = two steps: %g ns per event\n", best_two);
    printf("ratio %g on this machine: a change of about 1 ns is now visible,\n"
           "because the two clock reads are shared by one million events\n", best_two / best_one);
    printf("a batch is an average: one slow event is diluted, so the tail needs slide 9\n");
    return 0;
}
