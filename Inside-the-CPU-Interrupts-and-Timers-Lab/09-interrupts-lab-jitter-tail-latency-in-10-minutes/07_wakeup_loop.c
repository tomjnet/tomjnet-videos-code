/* Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 7: a wakeup latency loop like cyclictest (C version of 07_wakeup_loop.cpp) */
/* Build: make 07_wakeup_loop_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__linux__)
enum { kSamples = 2000 };                    /* 2 seconds at one wakeup per millisecond */
#else
enum { kSamples = 150 };                     /* coarse sleep timers: a wakeup can take 15 ms here */
#endif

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

static uint64_t to_us(int64_t ns) {          /* a duration as whole microseconds, never negative */
    int64_t us = ns / 1000;
    return us < 0 ? 0 : (uint64_t)us;
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

int main(void) {
    const int samples = kSamples;
    const int64_t interval = 1000 * 1000;        /* 1000 us in ns */
    uint64_t *lat_us = malloc((size_t)samples * sizeof *lat_us);   /* allocated once, before the loop */
    if (lat_us == NULL) return 1;
    size_t count = 0;

    /* like cyclictest: ask for a wakeup, measure how late it came */
    int64_t next = now_ns();
    for (int i = 0; i < samples; ++i) {
        next += interval;                        /* absolute deadline */
        sleep_until_ns(next);                    /* timer IRQ + scheduler */
        int64_t late = now_ns() - next;
        lat_us[count++] = to_us(late);           /* wakeup latency */
    }

    qsort(lat_us, count, sizeof lat_us[0], cmp_u64);
    printf("%d wakeups, one per 1000 us, latency = wakeup - deadline (this machine)\n", samples);
    printf("  min    %" PRIu64 " us\n", lat_us[0]);
    printf("  median %" PRIu64 " us\n", lat_us[count / 2]);
    printf("  max    %" PRIu64 " us\n", lat_us[count - 1]);
    printf("  jitter %" PRIu64 " us (max - min)\n", lat_us[count - 1] - lat_us[0]);
#if defined(__linux__)
    printf("no warm up and no percentiles yet: the next samples add them\n");
#else
    printf("not Linux: the sleep timer here can be as coarse as 15.6 ms, so the same loop\n"
           "shows a very different distribution; take the real numbers on Linux hardware\n");
#endif
    free(lat_us);
    return 0;
}
