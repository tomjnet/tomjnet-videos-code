/* Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 9: the report: an ascii histogram (C version of 09_report.cpp) */
/* Build: make 09_report_c */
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
enum { kSamples = 3000 };                    /* 3 seconds at one wakeup per millisecond */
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

#define NBUCKETS 16
static uint64_t buckets[NBUCKETS];

static void record(uint64_t us) {            /* slide 5: bucket b holds [2^b, 2^(b+1)) microseconds */
    size_t b = 0;
    while (us > 1 && b + 1 < NBUCKETS) {
        us >>= 1;
        ++b;
    }
    ++buckets[b];
}

static uint64_t one_wakeup(void) {           /* slide 7: how late did the wakeup come */
    static int64_t next = 0;                 /* C cannot start a static from a call: set it on first use */
    if (next == 0) next = now_ns();
    next += 1000 * 1000;                     /* 1000 us */
    sleep_until_ns(next);
    int64_t us = (now_ns() - next) / 1000;
    return us < 0 ? 0 : (uint64_t)us;
}

static int cmp_u64(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

static uint64_t percentile(const uint64_t *sorted, size_t n, double p) {   /* slide 4 */
    size_t rank = (size_t)ceil(p / 100.0 * (double)n);
    return sorted[rank == 0 ? 0 : rank - 1];
}

int main(void) {
    static uint64_t lat_us[kSamples];
    size_t count = 0;
    for (int i = 0; i < kWarmUp + kSamples; ++i) {   /* slide 8: warm up first, then record */
        uint64_t us = one_wakeup();
        if (i >= kWarmUp) {
            lat_us[count++] = us;
            record(us);
        }
    }
    qsort(lat_us, count, sizeof lat_us[0], cmp_u64);
    uint64_t p50 = percentile(lat_us, count, 50.0);
    uint64_t p99 = percentile(lat_us, count, 99.0);
    uint64_t p999 = percentile(lat_us, count, 99.9);
    uint64_t worst = lat_us[count - 1];

    printf("wakeup latency, %zu samples after %d warm up wakeups (this machine)\n", count, (int)kWarmUp);
    /* one row per bucket, bar length on a log scale so 1 hit shows */
    for (size_t b = 0; b < NBUCKETS; ++b) {
        if (buckets[b] == 0) continue;
        double hits = (double)buckets[b];
        size_t len = (size_t)(1.0 + 4.0 * log10(hits));
        printf("%6u us |", 1u << b);
        for (size_t k = 0; k < len; ++k) putchar('#');
        printf(" %" PRIu64 "\n", buckets[b]);
    }
    printf("p50 %" PRIu64 "  p99 %" PRIu64 "  p99.9 %" PRIu64 "  max %" PRIu64 " us\n", p50, p99, p999, worst);

    printf("with %zu samples p99.9 rests on very few points: a real run takes 100000 or more\n", count);
    return 0;
}
