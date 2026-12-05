/* Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 8: warm up, and keep the outliers (C version of 08_warm_up.cpp) */
/* Build: make 08_warm_up_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#if defined(__linux__)
enum { samples = 2000 };                     /* 2 seconds at one wakeup per millisecond */
#else
enum { samples = 100 };                      /* coarse sleep timers: a wakeup can take 15 ms here */
#endif
enum { warm_up = 200 };                      /* measured, then dropped */

/* a monotonic clock in nanoseconds and a sleep until an absolute deadline on it */
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static int64_t now_ns(void) {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (int64_t)((double)c.QuadPart * 1e9 / (double)f.QuadPart);
}
static void sleep_until_ns(int64_t deadline) {   /* Sleep takes relative milliseconds */
    for (;;) {
        int64_t left = deadline - now_ns();
        if (left <= 0) return;
        Sleep((DWORD)((left + 999999) / 1000000));
    }
}
#else
#include <errno.h>
#include <time.h>
static int64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}
static void sleep_until_ns(int64_t deadline) {   /* the absolute form: no drift between cycles */
    struct timespec ts;
    ts.tv_sec = (time_t)(deadline / 1000000000);
    ts.tv_nsec = (long)(deadline % 1000000000);
    while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL) == EINTR) {
    }
}
#endif

/* every wakeup, the warm up included, to compare later; C has no std::vector, so a fixed array */
static uint64_t all_us[4096];
static size_t all_count = 0;

/* one cycle of the loop of slide 7: sleep until the next absolute deadline, return how late we woke up */
static uint64_t one_wakeup(void) {
    static int64_t next = 0;                     /* C cannot start a static from a call: set it on first use */
    if (next == 0) next = now_ns();
    next += 1000 * 1000;                         /* 1000 us */
    sleep_until_ns(next);
    int64_t us = (now_ns() - next) / 1000;
    uint64_t result = us < 0 ? 0 : (uint64_t)us;
    if (all_count < sizeof all_us / sizeof all_us[0]) all_us[all_count++] = result;
    return result;
}

static uint64_t max_of(const uint64_t *v, size_t n) {
    uint64_t m = v[0];
    for (size_t i = 1; i < n; ++i)
        if (v[i] > m) m = v[i];
    return m;
}

int main(void) {
    static uint64_t lat_us[samples];             /* sized before the loop: no allocation in loop */
    size_t count = 0;

    /* first iterations pay page faults, cold caches, a sleepy core */
    for (int i = 0; i < warm_up + samples; ++i) {
        uint64_t us = one_wakeup();              /* same code path */
        if (i >= warm_up) lat_us[count++] = us;  /* keep steady state */
    }
    /* outliers are the result: never delete them, explain them */
    uint64_t worst = max_of(lat_us, count);

    printf("this machine, wakeup latency in us\n");
    printf("  very first wakeup        : %" PRIu64 "\n", all_us[0]);
    printf("  worst of the warm up     : %" PRIu64 "  (%d wakeups, dropped)\n", max_of(all_us, warm_up), warm_up);
    printf("  worst of the steady state: %" PRIu64 "  (%zu wakeups, kept)\n", worst, count);
    printf("the steady state maximum stays in the report: it is the finding, not an error\n");

    int ok = count == (size_t)samples && all_count == (size_t)(warm_up + samples);
    printf(ok ? "check: PASS (the warm up ran the same path and was not recorded)\n" : "check: FAIL\n");
    return ok ? 0 : 1;
}
