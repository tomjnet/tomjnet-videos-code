/* Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes - slide 6: chase: nanoseconds per hop (C version of 06_chase.cpp) */
/* Build: make 06_chase_c */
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

/* the chain of slide 5: one random cycle through every slot; the caller frees */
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

/* every hop needs the previous load: misses cannot overlap */
static uint32_t chase(const uint32_t *next, uint32_t i, size_t hops) {
    for (size_t h = 0; h < hops; ++h) i = next[i];
    return i;                       /* one cache line touched per hop */
}
/* sizes: 16 KiB, 256 KiB, 4 MiB, 64 MiB of 4 byte slots */
/* pos = chase(next, pos, hops);   ns per hop = median / hops */

typedef struct { const uint32_t *next; uint32_t pos; size_t hops; } WalkCtx;

static void walk_once(void *p) {
    WalkCtx *w = p;
    w->pos = chase(w->next, w->pos, w->hops);   /* continues where the last run stopped */
    sink(w->pos);
}

typedef struct { const char *name; size_t bytes; } Size;

int main(void) {
    const Size sizes[] = {
        {"16 KiB", (size_t)16 << 10},
        {"256 KiB", (size_t)256 << 10},
        {"4 MiB", (size_t)4 << 20},
        {"64 MiB", (size_t)64 << 20},
    };
    const size_t nsizes = sizeof sizes / sizeof sizes[0];
    const size_t hops = (size_t)1 << 19;

    /* correctness first: a full lap over the smallest chain must come back to slot 0, and not earlier */
    {
        size_t n = sizes[0].bytes / sizeof(uint32_t);
        uint32_t *small = make_chain(n);
        if (small == NULL) {
            printf("FAIL: out of memory\n");
            return 1;
        }
        int early = 0;
        uint32_t p = 0;
        for (size_t h = 1; h < n; ++h) {
            p = chase(small, p, 1);
            if (p == 0) early = 1;
        }
        p = chase(small, p, 1);
        free(small);                            /* C has no destructor: free before every exit */
        if (early || p != 0) {
            printf("FAIL: the chain is not one single cycle\n");
            return 1;
        }
        printf("one lap over %u slots returns to slot 0: the chain is one cycle\n\n", (unsigned)n);
    }

    printf("pointer chasing, %u hops per run, this machine\n", (unsigned)hops);
    printf("  buffer      ns per hop (median)   ns per hop (min)   against 16 KiB\n");
    double first = 0.0;
    for (size_t k = 0; k < nsizes; ++k) {
        uint32_t *next = make_chain(sizes[k].bytes / sizeof(uint32_t));
        if (next == NULL) {
            printf("FAIL: out of memory\n");
            return 1;
        }
        WalkCtx wc = { next, 0, hops };
        BenchResult r = bench_ns(walk_once, &wc, 2, 9);
        free(next);
        double median = r.median_ns / (double)hops;
        double best = r.min_ns / (double)hops;
        if (first == 0.0) first = median;
        printf("  %-10s%14.2f%22.2f%15.2fx\n", sizes[k].name, median, best, median / first);
    }
    printf("\na step appears where the working set leaves a cache level (compare with lscpu -C)\n");
    printf("typical shape: about 1 ns in L1, a few in L2, 10 to 40 in L3, near 100 in DRAM\n");
    printf("the 64 MiB row also pays for address translation (TLB misses): episode 6\n");
    printf("timings from a VM or a busy machine are noisy: repeat on real Linux hardware\n");
    return 0;
}
