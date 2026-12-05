/* TSC, HPET and Hardware Time Sources in 8 Minutes - slide 9: back to back timestamps: the real cost (C version of 09_back_to_back.cpp) */
/* Build: make 09_back_to_back_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- timing: now_ns() is the C twin of steady_clock::now() ---- */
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

/* the tick of the clock behind now_ns(), in nanoseconds */
static double clock_tick_ns(void) {
#if defined(_WIN32)
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return 1e9 / (double)f.QuadPart;
#else
    struct timespec r;
    if (clock_getres(CLOCK_MONOTONIC, &r) != 0) return 0.0;
    return (double)r.tv_sec * 1e9 + (double)r.tv_nsec;
#endif
}

/* the active clocksource, so the numbers below have a name next to them (empty off Linux) */
static void current_clocksource(char *out, size_t size) {
    out[0] = '\0';
    FILE *in = fopen("/sys/devices/system/clocksource/clocksource0/current_clocksource", "r");
    if (in == NULL) return;
    if (fgets(out, (int)size, in) == NULL) out[0] = '\0';
    fclose(in);
    out[strcspn(out, "\r\n")] = '\0';
}

static int cmp_i64(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

int main(void) {
    /* two timestamps with nothing in between: the delta is the cost */
    const size_t n = 1000000;
    int64_t *d = malloc(n * sizeof *d);
    if (d == NULL) {
        printf("out of memory\n");
        return 1;
    }
    for (size_t i = 0; i < n; ++i) {
        double t0 = now_ns();                   /* vDSO: no system call */
        double t1 = now_ns();                   /* reads the clocksource */
        d[i] = (int64_t)(t1 - t0);
    }
    qsort(d, n, sizeof d[0], cmp_i64);          /* then min, median, p99 */
    /* typical with tsc: 15 to 30 ns; with hpet: 500 to 2000 ns */
    /* zeros: the clock ticks slower than the call returns */

    char source[256];
    current_clocksource(source, sizeof source);
    printf("clocksource: %s\n", source[0] == '\0' ? "unknown (not Linux: the operating system picks the counter)" : source);
#if defined(_WIN32)
    printf("now_ns() reads QueryPerformanceCounter, tick: %.2f ns, is_steady: true\n", clock_tick_ns());
#else
    printf("now_ns() reads CLOCK_MONOTONIC, tick: %.2f ns, is_steady: true\n", clock_tick_ns());
#endif

#define AT(q) d[((size_t)((q) * (double)n) < n - 1) ? (size_t)((q) * (double)n) : n - 1]
    printf("cost of one now_ns() on this machine, %zu back to back pairs:\n", n);
    printf("  min    %" PRId64 " ns\n", d[0]);
    printf("  median %" PRId64 " ns\n", AT(0.50));
    printf("  p99    %" PRId64 " ns\n", AT(0.99));
    printf("  p99.9  %" PRId64 " ns\n", AT(0.999));
    printf("  max    %" PRId64 " ns   (an interrupt or a preemption landed between the two reads)\n", d[n - 1]);
#undef AT

    size_t zeros = 0;
    for (size_t i = 0; i < n; ++i)
        if (d[i] == 0) ++zeros;
    size_t first_nonzero = 0;                    /* sorted: the first value above 0 */
    while (first_nonzero < n && d[first_nonzero] <= 0) ++first_nonzero;
    printf("  zeros  %zu of %zu", zeros, n);
    if (zeros > 0 && first_nonzero < n)
        printf("   (the clock is coarser than the call: smallest step seen %" PRId64 " ns)", d[first_nonzero]);
    printf("\n");

    /* a steady clock never goes backwards: that is a correctness check, the timings are not */
    if (d[0] < 0) {
        printf("FAIL: the monotonic clock went backwards by %" PRId64 " ns\n", -d[0]);
        free(d);
        return 1;
    }
    printf("with hpet or acpi_pm as clocksource the median would be 500 to 2000 ns: every call a system call\n");
    free(d);
    return 0;
}
