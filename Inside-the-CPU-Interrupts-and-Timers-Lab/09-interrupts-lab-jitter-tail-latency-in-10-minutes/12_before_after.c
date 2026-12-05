/* Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 12: the whole experiment in one program (C version of 12_before_after.cpp) */
/* Build: make 12_before_after_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <inttypes.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__linux__)
#include <errno.h>
#include <sched.h>
#include <string.h>
enum { kSamples = 2000 };                    /* 2 seconds per run at one wakeup per millisecond */
#else
enum { kSamples = 100 };                     /* coarse sleep timers: a wakeup can take 15 ms here */
#endif
enum { kWarmUp = 200 };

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

typedef struct { uint64_t p50; uint64_t p99; uint64_t p999; uint64_t max; } Stats;

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static uint64_t percentile(const uint64_t *sorted, size_t n, double p) {   /* slide 4 */
    size_t rank = (size_t)ceil(p / 100.0 * (double)n);
    return sorted[rank == 0 ? 0 : rank - 1];
}

/* warm up, the wakeup loop, one sort, the percentiles: slides 4, 7 and 8 in one function.
   C has no destructor: the buffer is freed before every return */
static int measure(int samples, Stats *out) {
    uint64_t *lat_us = malloc((size_t)samples * sizeof *lat_us);
    if (lat_us == NULL) return -1;
    size_t count = 0;
    int64_t next = now_ns();
    for (int i = 0; i < kWarmUp + samples; ++i) {
        next += 1000 * 1000;                     /* 1000 us */
        sleep_until_ns(next);
        int64_t us = (now_ns() - next) / 1000;
        if (i >= kWarmUp) lat_us[count++] = us < 0 ? 0 : (uint64_t)us;
    }
    qsort(lat_us, count, sizeof lat_us[0], cmp_u64);
    out->p50 = percentile(lat_us, count, 50.0);
    out->p99 = percentile(lat_us, count, 99.0);
    out->p999 = percentile(lat_us, count, 99.9);
    out->max = lat_us[count - 1];
    free(lat_us);
    return 0;
}

static void print_row(const char *name, uint64_t before, uint64_t after) {
    printf("  %-6s%10" PRIu64 "%10" PRIu64 "\n", name, before, after);
}

int main(void) {
    const int samples = kSamples;
    Stats before, after;

    /* change one thing: pin this thread to CPU 3, then measure again */
    if (measure(samples, &before) != 0) return 1;   /* scheduler may migrate */
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(3, &set);
    int rc = sched_setaffinity(0, sizeof(set), &set);     /* 1 system call, once */
    if (rc != 0) {                               /* fewer than 4 CPUs, or a cpuset that excludes CPU 3 */
        printf("sched_setaffinity to CPU 3 refused: %s, using CPU 0\n", strerror(errno));
        CPU_ZERO(&set);
        CPU_SET(0, &set);
        rc = sched_setaffinity(0, sizeof(set), &set);
    }
    printf(rc == 0 ? "the one change: thread pinned to one CPU\n"
                   : "the thread could not be pinned: the two columns are two unchanged runs\n");
#else
    printf("this sample needs Linux: it would pin the thread with sched_setaffinity here.\n"
           "No change was made, so any difference below is run to run noise:\n"
           "the reason every run of a latency experiment is repeated.\n");
#endif
    if (measure(samples, &after) != 0) return 1;    /* same loop, same n */

    printf("wakeup latency in us, %d samples per run (this machine)\n", samples);
    printf("            before     after\n");
    /* compare the distributions row by row, never the averages */
    print_row("p50",   before.p50,  after.p50);
    print_row("p99",   before.p99,  after.p99);
    print_row("p99.9", before.p999, after.p999);
    print_row("max",   before.max,  after.max);

    printf("p99.9 of %d samples rests on very few points: repeat the run, or take 100000\n", samples);
    printf("on a quiet machine the columns look alike; with real IRQ load the tail rows differ first\n");
    return 0;
}
