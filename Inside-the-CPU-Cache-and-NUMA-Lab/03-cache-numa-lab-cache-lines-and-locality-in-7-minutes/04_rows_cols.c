/* Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 4: rows against columns (C version of 04_rows_cols.cpp) */
/* Build: make 04_rows_cols_c
   Run:   ./04_rows_cols_c         both walks, timed, with the ratio
          ./04_rows_cols_c rows    only the row walk (for perf stat, see 08_perf_stat.sh)
          ./04_rows_cols_c cols    only the column walk */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
#include <time.h>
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

#define N ((size_t)2048)                 /* 2048 x 2048 ints: 16 MiB */

/* what the C++ lambdas captured by reference, passed as the context pointer */
typedef struct {
    const int *m;
    long long rows_sum;
    long long cols_sum;
} Walk;

static void by_rows(void *ctx) {
    Walk *w = ctx;
    long long sum = 0;
    /* by rows: memory order, 1 new cache line per 16 elements */
    for (size_t r = 0; r < N; ++r)
        for (size_t c = 0; c < N; ++c)
            sum += w->m[r * N + c];
    w->rows_sum = sum;
    sink((uint64_t)sum);
}

static void by_cols(void *ctx) {
    Walk *w = ctx;
    long long sum = 0;
    /* by columns: jumps 8 KiB each step, 1 new cache line per element */
    for (size_t c = 0; c < N; ++c)
        for (size_t r = 0; r < N; ++r)
            sum += w->m[r * N + c];
    w->cols_sum = sum;
    sink((uint64_t)sum);
}

/* fixed-seed xorshift64: the C stand-in for std::mt19937 (the sums differ from the C++ run) */
static uint64_t rng_state = 2048;
static uint64_t rng(void) {
    uint64_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rng_state = x;
    return x;
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "both";
    if (strcmp(mode, "both") != 0 && strcmp(mode, "rows") != 0 && strcmp(mode, "cols") != 0) {
        printf("usage: 04_rows_cols_c [rows|cols]\n");
        return 0;
    }

    int *m = malloc(N * N * sizeof *m);
    if (m == NULL) {
        printf("FAILED: out of memory\n");
        return 1;
    }
    for (size_t i = 0; i < N * N; ++i) m[i] = (int)(rng() & 0xFF);

    Walk w = { m, 0, 0 };
    int rc = 0;

    const double elements = (double)(N * N);
    printf("matrix: %u x %u int, %u MiB, one row is %u KiB\n", (unsigned)N, (unsigned)N,
           (unsigned)((N * N * sizeof(int)) / (1024 * 1024)), (unsigned)((N * sizeof(int)) / 1024));

    if (strcmp(mode, "rows") == 0) {
        for (int i = 0; i < 8; ++i) by_rows(&w);             /* long enough for perf stat to see the walk */
        printf("rows: sum %lld\n", w.rows_sum);
        goto done;
    }
    if (strcmp(mode, "cols") == 0) {
        for (int i = 0; i < 8; ++i) by_cols(&w);
        printf("cols: sum %lld\n", w.cols_sum);
        goto done;
    }

    {
        const BenchResult rows = bench_ns(by_rows, &w, 1, 7);
        const BenchResult cols = bench_ns(by_cols, &w, 1, 7);
        printf("by rows:    median %g ns per element, min %g, this machine\n",
               rows.median_ns / elements, rows.min_ns / elements);
        printf("by columns: median %g ns per element, min %g, this machine\n",
               cols.median_ns / elements, cols.min_ns / elements);
        printf("columns against rows: %gx, this machine\n", cols.median_ns / rows.median_ns);
        printf("same sum both ways: %lld\n", w.rows_sum);

        if (w.rows_sum != w.cols_sum) {
            printf("FAILED: the two walks disagree (%lld against %lld)\n", w.rows_sum, w.cols_sum);
            rc = 1;
        }
    }
done:
    free(m);                         /* C has no std::vector destructor: free on every path */
    return rc;
}
