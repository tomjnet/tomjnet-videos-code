/* Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes - slide 4: latency is not bandwidth (C version of 04_latency_vs_bandwidth.cpp) */
/* Build: make 04_latency_vs_bandwidth_c */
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
    for (int i = 0; i < warmup; ++i) f(ctx);      /* warm up: caches, branch predictor, page faults */
    for (int i = 0; i < repeats; ++i) {
        double t0 = now_ns();
        f(ctx);
        samples[i] = now_ns() - t0;
    }
    qsort(samples, (size_t)repeats, sizeof samples[0], cmp_double);
    BenchResult r = { samples[0], samples[repeats / 2] };
    return r;
}

/* fixed-seed generator: C has no std::mt19937 */
static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

/* the latency side of the comparison: the chain and the chase of slides 5 and 6 */
static uint32_t *make_chain(size_t slots) {
    uint32_t *next = malloc(slots * sizeof *next);
    if (next == NULL) return NULL;
    for (size_t i = 0; i < slots; ++i) next[i] = (uint32_t)i;
    uint64_t rng = 42;
    for (size_t i = slots - 1; i > 0; --i) {
        size_t j = (size_t)(splitmix64(&rng) % i);
        uint32_t t = next[i];
        next[i] = next[j];
        next[j] = t;
    }
    return next;
}

static uint32_t chase(const uint32_t *next, uint32_t i, size_t hops) {
    for (size_t h = 0; h < hops; ++h) i = next[i];
    return i;
}

typedef struct { char *src; char *dst; size_t bytes; } CopyCtx;

static void copy_once(void *p) {
    CopyCtx *c = p;
    memcpy(c->dst, c->src, c->bytes);
    sink((uint64_t)c->dst[4096]);
}

typedef struct { const uint32_t *next; uint32_t pos; size_t hops; } WalkCtx;

static void walk_once(void *p) {
    WalkCtx *w = p;
    w->pos = chase(w->next, w->pos, w->hops);
    sink(w->pos);
}

int main(void) {
    int rc = 1;
    const size_t bytes = (size_t)64 << 20;
    char *src = malloc(bytes);
    char *dst = malloc(bytes);
    uint32_t *next = NULL;
    if (src == NULL || dst == NULL) {
        printf("FAIL: out of memory\n");
        goto done;                                  /* C has no destructor: one cleanup label frees all */
    }
    memset(src, 1, bytes);
    memset(dst, 0, bytes);

    /* bandwidth: bytes per second of one big sequential copy */
    CopyCtx cc = { src, dst, bytes };
    BenchResult copy = bench_ns(copy_once, &cc, 3, 21);
    double gb_per_s = (64.0 / 1024.0) / (copy.median_ns * 1e-9);
    /* typical DRAM: tens of GB per second, yet about 100 ns per miss */
    /* latency: how long ONE access waits; bandwidth: bytes per second */
    /* 100 ns at 3 GHz is about 300 cycles of a core doing nothing */

    printf("bandwidth, this machine: 64 MiB copied in %.2f ms (median), %.2f GiB per second\n",
           copy.median_ns / 1e6, gb_per_s);
    double line_ns = 64.0 / (gb_per_s * 1024.0 * 1024.0 * 1024.0) * 1e9;
    printf("  at that rate one 64 byte cache line costs %.2f ns of a running stream\n", line_ns);

    /* latency: dependent accesses over 64 MiB, one at a time, nothing to stream */
    const size_t hops = (size_t)1 << 19;
    next = make_chain(bytes / sizeof(uint32_t));
    if (next == NULL) {
        printf("FAIL: out of memory\n");
        goto done;
    }
    WalkCtx wc = { next, 0, hops };
    BenchResult walk = bench_ns(walk_once, &wc, 1, 7);
    double ns_per_hop = walk.median_ns / (double)hops;
    printf("latency, this machine: %.2f ns per dependent access over 64 MiB\n", ns_per_hop);
    printf("  ratio, this machine: one isolated access costs %.2f times a streamed cache line\n",
           ns_per_hop / line_ns);
    printf("same DRAM, two numbers: a stream is limited by bandwidth, a chase by latency\n");
    printf("timings from a VM or a busy machine are noisy: repeat on real Linux hardware\n");
    rc = 0;

done:
    free(next);
    free(dst);
    free(src);
    return rc;
}
