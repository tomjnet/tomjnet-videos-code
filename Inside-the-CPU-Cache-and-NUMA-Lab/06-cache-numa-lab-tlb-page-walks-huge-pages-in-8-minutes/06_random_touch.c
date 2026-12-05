/* TLBs, Page Walks and Huge Pages in 8 Minutes - slide 6: the workload: one byte per random page (C version of 06_random_touch.cpp) */
/* Build: make 06_random_touch_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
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

/* fixed-seed generator in place of std::mt19937{42}: the shuffle differs from the C++ run */
static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

enum { kBytes = 256u << 20, kPage = 4096, kPages = kBytes / kPage };

/* the lambda's captures, spelled out: the page order and the buffer */
typedef struct { const uint32_t *order; size_t count; const unsigned char *p; } TouchCtx;

static void touch(void *ctx) {
    const TouchCtx *c = ctx;
    uint64_t sum = 0;
    for (size_t i = 0; i < c->count; ++i) sum += c->p[(size_t)c->order[i] * kPage];  /* TLB miss */
    sink(sum);          /* 64 entries x 4 KiB reach only 256 KiB */
}

int main(void) {
    /* 256 MiB, one byte per random page: 65536 pages of 4 KiB */
    const size_t count = kPages;
    uint32_t *order = malloc(count * sizeof *order);          /* page numbers */
    uint32_t *shuffled = malloc(count * sizeof *shuffled);
    unsigned char *buffer = malloc(kBytes);
    int rc = 0;
    if (order == NULL || shuffled == NULL || buffer == NULL) {
        printf("no 256 MiB to allocate here: on real hardware you would see both timings and their ratio\n");
        goto done;
    }
    for (size_t i = 0; i < count; ++i) order[i] = (uint32_t)i;
    uint64_t seed = 42;
    for (size_t i = count - 1; i > 0; --i) {                   /* Fisher Yates */
        const size_t j = (size_t)(splitmix64(&seed) % (i + 1));
        const uint32_t t = order[i];
        order[i] = order[j];
        order[j] = t;
    }

    /* the buffer: every byte is 1, so one pass must add exactly one per page; filling it is the first touch */
    memset(buffer, 1, kBytes);
    memcpy(shuffled, order, count * sizeof *order);

    /* same pages, same count, two orders: the context points at "order" */
    for (size_t i = 0; i < count; ++i) order[i] = (uint32_t)i;
    TouchCtx ctx = { order, count, buffer };
    const BenchResult in_order = bench_ns(touch, &ctx, 3, 21);
    memcpy(order, shuffled, count * sizeof *order);
    const BenchResult scattered = bench_ns(touch, &ctx, 3, 21);

    const double pages = (double)count;
    printf("one byte per page over %u MiB: %u pages of %u bytes, %u MiB of cache lines touched\n\n",
           (unsigned)(kBytes >> 20), (unsigned)count, (unsigned)kPage, (unsigned)((count * 64) >> 20));
    printf("  pages in order : min %.2f ns per touch, median %.2f ns (this machine)\n",
           in_order.min_ns / pages, in_order.median_ns / pages);
    printf("  pages shuffled : min %.2f ns per touch, median %.2f ns (this machine)\n",
           scattered.min_ns / pages, scattered.median_ns / pages);
    printf("  ratio          : %.2fx (this machine)\n\n", scattered.median_ns / in_order.median_ns);
    printf("the shuffled order needs %u translations and a TLB holds about 64 plus 1536:\n"
           "nearly every touch pays a page walk. Where transparent huge pages are set to always, this\n"
           "buffer may already sit on 2 MiB pages: 07_madvise_huge controls the page size explicitly.\n",
           (unsigned)count);

    /* correctness: 48 passes (2 x (3 warm up + 21 repeats)), each adds one per page */
    const uint64_t expected = 48u * (uint64_t)count;
    if (g_sink != expected) {
        printf("FAIL: checksum %" PRIu64 ", expected %" PRIu64 "\n", (uint64_t)g_sink, expected);
        rc = 1;
        goto done;
    }
    printf("checksum ok: %" PRIu64 " touches\n", expected);

done:   /* C has no destructor: one exit frees everything */
    free(buffer);
    free(shuffled);
    free(order);
    return rc;
}
