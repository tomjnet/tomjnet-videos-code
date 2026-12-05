/* clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 4: resolution is not cost (C version of 04_resolution.cpp) */
/* Build: make 04_resolution_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* CLOCK_MONOTONIC_RAW, CLOCK_MONOTONIC_COARSE */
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

/* the tick of now_ns itself: the C twin of steady_clock::period */
static double now_ns_tick(void) {
#if defined(_WIN32)
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return 1e9 / (double)f.QuadPart;
#else
    struct timespec res;
    if (clock_getres(CLOCK_MONOTONIC, &res) != 0) return 0.0;
    return (double)res.tv_sec * 1e9 + (double)res.tv_nsec;
#endif
}

#if defined(__linux__)
static long gap_of_pair(clockid_t id) {
    struct timespec a = {0}, b = {0};
    clock_gettime(id, &a);
    clock_gettime(id, &b);
    return (long)(b.tv_sec - a.tv_sec) * 1000000000L + (b.tv_nsec - a.tv_nsec);
}

static void report(const char *name, clockid_t id) {
    struct timespec res = {0};
    if (clock_getres(id, &res) != 0) {
        printf("  %s: not available on this kernel\n", name);
        return;
    }
    long step = 0;                               /* smallest step the clock was seen to take */
    (void)gap_of_pair(id);                       /* the first pair warms up the vDSO page and is not counted */
    long total = 0;
    enum { kPairs = 100000 };
    for (int i = 0; i < kPairs; ++i) {
        const long gap = gap_of_pair(id);
        total += gap;
        if (gap > 0 && (step == 0 || gap < step)) step = gap;
    }
    printf("  %s: clock_getres %ld ns, smallest step seen %ld ns, mean gap of an empty read pair %g ns\n",
           name, (long)res.tv_sec * 1000000000L + res.tv_nsec, step, (double)total / kPairs);
}
#endif

int main(void) {
#if defined(__linux__)
    /* clock_getres: the smallest step the clock can report */
    struct timespec res = {0};
    clock_getres(CLOCK_MONOTONIC, &res);         /* typical: 1 ns */
    long step_ns = res.tv_nsec;

    /* resolution is not cost: a 1 ns step still takes
       about 20 ns to read, so two reads are never 1 ns apart */
    struct timespec a = {0}, b = {0};
    clock_gettime(CLOCK_MONOTONIC, &a);
    clock_gettime(CLOCK_MONOTONIC, &b);
    long gap_ns = (long)(b.tv_sec - a.tv_sec) * 1000000000L
                + (b.tv_nsec - a.tv_nsec);       /* the real floor */

    printf("CLOCK_MONOTONIC on this machine: step %ld ns, first empty read pair %ld ns"
           " (cold: the first pair is the slowest)\n\n", step_ns, gap_ns);
    printf("resolution against the floor, 100000 empty pairs per clock (this machine):\n");
    report("CLOCK_REALTIME        ", CLOCK_REALTIME);
    report("CLOCK_MONOTONIC       ", CLOCK_MONOTONIC);
    report("CLOCK_MONOTONIC_RAW   ", CLOCK_MONOTONIC_RAW);
    report("CLOCK_MONOTONIC_COARSE", CLOCK_MONOTONIC_COARSE);
    printf("  a coarse clock only advances on the kernel tick, so its read is the cheapest\n");
    printf("  a step larger than clock_getres (100 ns is typical in a virtual machine such as WSL) means\n"
           "  the clocksource counts in coarser units than the call admits: take timings on real hardware\n\n");
#else
    printf("this sample needs Linux: clock_getres and the gap of an empty clock_gettime pair per clock\n\n");
#endif

    /* portable: the same two numbers for now_ns (CLOCK_MONOTONIC on Linux, QueryPerformanceCounter on Windows) */
    const double tick_ns = now_ns_tick();
    double step = 0.0;
    double total = 0.0;
    enum { kPairs = 100000 };
    for (int i = 0; i < kPairs; ++i) {
        double t0 = now_ns();
        double t1 = now_ns();
        const double gap = t1 - t0;
        total += gap;
        if (gap > 0.0) step = (step == 0.0 || gap < step) ? gap : step;
    }
    printf("now_ns: tick of the clock %g ns, smallest step seen %g ns, mean gap of an empty pair %g ns"
           " (this machine)\n", tick_ns, step, total / kPairs);
    printf("the gap, not the resolution, is the floor of anything timed with one read pair\n");
    return 0;
}
