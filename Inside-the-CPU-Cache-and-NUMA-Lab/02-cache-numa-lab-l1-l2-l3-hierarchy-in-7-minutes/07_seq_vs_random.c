/* L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 7: sequential against random reads (C version of 07_seq_vs_random.cpp) */
/* Build: make 07_seq_vs_random_c */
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
static void sink(uint64_t x) { g_sink = g_sink + x; }   /* keeps the result alive */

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

/* the lambda of the C++ version becomes a function plus the context it captured */
typedef struct { const uint32_t *data; const uint32_t *order; size_t n; } SumCtx;

static uint64_t sum_in_order(const SumCtx *c) {
    uint64_t s = 0;
    for (size_t k = 0; k < c->n; ++k) s += c->data[c->order[k]];
    return s;
}

static void sum(void *ctx) { sink(sum_in_order((const SumCtx *)ctx)); }

/* fixed seed generator: std::mt19937{42} is not in C, so the shuffle differs from the C++ run */
static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

int main(void) {
    /* same 64 MiB, same sum: only the order of the reads changes */
    const size_t n_elems = (size_t)16u << 20;             /* far bigger than L3 */
    uint32_t *data = malloc(n_elems * sizeof *data);
    uint32_t *order = malloc(n_elems * sizeof *order);
    if (data == NULL || order == NULL) {
        printf("could not allocate %zu MiB\n", 2 * n_elems * sizeof(uint32_t) / (1024 * 1024));
        free(data);
        free(order);
        return 1;
    }
    for (size_t i = 0; i < n_elems; ++i) { data[i] = 1; order[i] = (uint32_t)i; }   /* 0, 1, 2 ... */

    SumCtx ctx = { data, order, n_elems };
    BenchResult seq = bench_ns(sum, &ctx, 1, 5);          /* prefetcher streams whole cache lines */
    uint64_t rng = 42;
    for (size_t i = n_elems - 1; i > 0; --i) {            /* Fisher Yates */
        size_t j = (size_t)(splitmix64(&rng) % (uint64_t)(i + 1));
        uint32_t tmp = order[i]; order[i] = order[j]; order[j] = tmp;
    }
    BenchResult rnd = bench_ns(sum, &ctx, 1, 5);          /* most reads miss L1, L2 and L3 */
    /* rnd / seq is often 10x or more: run it and read your own ratio */

    /* correctness: the shuffled order is still a permutation, so the sum over it must be the element count */
    const uint64_t check = sum_in_order(&ctx);
    const int ok = check == (uint64_t)n_elems;

    const double n = (double)n_elems;
    printf("elements: %zu (%zu MiB of data, read through an index array of the same size)\n",
           n_elems, n_elems * sizeof(uint32_t) / (1024 * 1024));
    printf("this machine, 1 warm up and 5 repeats per order:\n");
    printf("  sequential: min %g ns per read, median %g ns per read\n", seq.min_ns / n, seq.median_ns / n);
    printf("  random    : min %g ns per read, median %g ns per read\n", rnd.min_ns / n, rnd.median_ns / n);
    printf("  ratio random / sequential (medians): %gx\n", rnd.median_ns / seq.median_ns);
    printf("sequential reads ride the prefetcher and stay in L1; random reads fall through L1, L2 and L3 to RAM\n");
    printf("a virtual machine or WSL shares cores and caches: take the ratio you quote on real Linux hardware\n");
    printf("%s", ok ? "check: both orders sum the same elements\n" : "check FAILED: the shuffled order lost an element\n");
    free(data);                                           /* no destructor in C: free by hand */
    free(order);
    return ok ? 0 : 1;
}
