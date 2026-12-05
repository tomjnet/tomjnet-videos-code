/* Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 5: the stride sweep (C version of 05_stride_sweep.cpp) */
/* Build: make 05_stride_sweep_c */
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

static double first_ns = 0.0;                                 /* cost per touch at stride 1, the baseline */

static void report(size_t stride, double ns_per_touch) {
    if (stride == 1) first_ns = ns_per_touch;
    printf("  stride %2u ints (%3u bytes): %8.3f ns per touched element, %.1fx stride 1, this machine\n",
           (unsigned)stride, (unsigned)(stride * sizeof(int)), ns_per_touch, ns_per_touch / first_ns);
}

/* the C++ lambda captured a, n and stride; here they travel in a context struct */
typedef struct { const uint32_t *a; size_t n; size_t stride; } Sweep;

static void touch(void *ctx) {
    const Sweep *s = ctx;
    uint64_t sum = 0;
    for (size_t i = 0; i < s->n; i += s->stride) sum += s->a[i];
    sink(sum);
}

int main(void) {
    const size_t n = ((size_t)64 << 20) / sizeof(int);       /* 64 MiB of int: far beyond the caches */
    uint32_t *a = malloc(n * sizeof *a);                      /* 4 byte elements, as the int of the slide */
    if (a == NULL) {
        printf("FAILED: out of memory\n");
        return 1;
    }
    for (size_t i = 0; i < n; ++i) a[i] = (uint32_t)(i & 0xFF);   /* first touch: real pages */

    printf("array: %u ints, %u MiB\n", (unsigned)n, (unsigned)((n * sizeof(int)) / (1024 * 1024)));

    /* touch every stride-th int of 64 MiB: cost per touched element */
    for (size_t stride = 1; stride <= 64; stride *= 2) {
        Sweep s = { a, n, stride };
        BenchResult r = bench_ns(touch, &s, 3, 21);
        report(stride, r.median_ns / (double)(n / stride));
    }   /* stride 16 is 64 bytes: from here on, 1 line per touch */

    printf("read the knee: the cost per touch climbs while touches share a 64 byte line\n"
           "(stride 1 to 8) and stops doubling from stride 16 on, where every touch is a new line.\n"
           "what growth remains after the knee is the prefetcher falling behind the bigger jumps.\n"
           "at stride 1 the compiler may vectorize the sum, which makes the first step look bigger.\n");
    free(a);                         /* C has no std::vector destructor */
    return 0;
}
