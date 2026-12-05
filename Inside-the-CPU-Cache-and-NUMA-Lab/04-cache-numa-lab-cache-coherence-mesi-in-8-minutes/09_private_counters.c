/* Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 9: two private counters (C version of 09_private_counters.cpp) */
/* Build: make 09_private_counters_c
   Timings are from this machine and this run; read your own ratio on real Linux hardware. */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(_MSC_VER)
#pragma warning(disable : 4324)             /* "structure was padded due to alignment specifier": that is the point */
#endif

/* ---- threads: C11 <threads.h>; MinGW lacks it, so map the two calls onto pthreads ---- */
#if defined(__MINGW32__)
#include <pthread.h>
typedef pthread_t thrd_t;
typedef int (*thrd_start_t)(void *);
enum { thrd_success = 0, thrd_error = 2 };
struct thrd_boot { thrd_start_t fn; void *arg; };
static void *thrd_boot_run(void *p) {
    struct thrd_boot b = *(struct thrd_boot *)p;
    free(p);
    return (void *)(intptr_t)b.fn(b.arg);
}
static int thrd_create(thrd_t *t, thrd_start_t fn, void *arg) {
    struct thrd_boot *b = malloc(sizeof *b);
    if (b == NULL) return thrd_error;
    b->fn = fn;
    b->arg = arg;
    if (pthread_create(t, NULL, thrd_boot_run, b) != 0) { free(b); return thrd_error; }
    return thrd_success;
}
static int thrd_join(thrd_t t, int *res) {
    void *r = NULL;
    if (pthread_join(t, &r) != 0) return thrd_error;
    if (res != NULL) *res = (int)(intptr_t)r;
    return thrd_success;
}
#else
#include <threads.h>
#endif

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

#if defined(__linux__)
#include <unistd.h>
#endif

/* std::thread::hardware_concurrency has no C twin: ask the operating system */
static long logical_cpus(void) {
#if defined(__linux__)
    return sysconf(_SC_NPROCESSORS_ONLN);
#elif defined(_WIN32)
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return (long)si.dwNumberOfProcessors;
#else
    return 0;                               /* unknown, as hardware_concurrency would say */
#endif
}

enum { kIters = 2000000 };                  /* adds per thread, per run */
enum { kRuns = 1 + 5 };                     /* bench_ns below: 1 warm up plus 5 timed runs */

static void start_or_die(thrd_t *t, thrd_start_t fn, void *arg) {
    if (thrd_create(t, fn, arg) != thrd_success) { fprintf(stderr, "thread start failed\n"); exit(1); }
}

/* the version of slide 8, for the comparison: one counter, two writers */
static int shared_work(void *arg) {
    atomic_ullong *shared = (atomic_ullong *)arg;
    for (int i = 0; i < kIters; ++i)
        atomic_fetch_add_explicit(shared, 1, memory_order_relaxed);
    return 0;
}

static void shared_run(void *ctx) {
    thrd_t a, b;
    start_or_die(&a, shared_work, ctx);
    start_or_die(&b, shared_work, ctx);
    thrd_join(a, NULL);
    thrd_join(b, NULL);
}

static BenchResult shared_counter(uint64_t *total) {
    static atomic_ullong shared = 0;
    BenchResult t = bench_ns(shared_run, (void *)&shared, 1, 5);
    *total = (uint64_t)atomic_load(&shared);
    sink(*total);
    return t;
}

typedef struct { _Alignas(64) atomic_ullong n; } Counter;
static Counter mine[2];                     /* two lines, one writer each */

/* no lambda capturing an id: each thread gets a pointer to its own counter */
static int private_work(void *arg) {
    Counter *c = (Counter *)arg;
    for (int i = 0; i < kIters; ++i)
        atomic_fetch_add_explicit(&c->n, 1, memory_order_relaxed);
    return 0;                               /* line stays Modified: L1 hits */
}

static void private_run(void *ctx) {
    (void)ctx;
    thrd_t a, b;
    start_or_die(&a, private_work, &mine[0]);   /* zero coherence traffic */
    start_or_die(&b, private_work, &mine[1]);
    thrd_join(a, NULL);
    thrd_join(b, NULL);
}

int main(void) {
    printf("logical CPUs: %ld\n", logical_cpus());

    atomic_init(&mine[0].n, 0);
    atomic_init(&mine[1].n, 0);
    BenchResult t = bench_ns(private_run, NULL, 1, 5);
    sink((uint64_t)atomic_load(&mine[0].n) + (uint64_t)atomic_load(&mine[1].n));  /* same total, summed late */

    uint64_t shared_total = 0;
    const BenchResult s = shared_counter(&shared_total);
    const uint64_t private_total = (uint64_t)atomic_load(&mine[0].n) + (uint64_t)atomic_load(&mine[1].n);
    const uint64_t expected = (uint64_t)kRuns * 2u * (uint64_t)kIters;
    const uintptr_t distance = (uintptr_t)&mine[1] - (uintptr_t)&mine[0];

    printf("sizeof(Counter) %u, distance between the two counters %u bytes: one cache line each\n",
           (unsigned)sizeof(Counter), (unsigned)distance);
    printf("one shared counter    : median %.2f ms, min %.2f ms (this machine)\n",
           s.median_ns / 1e6, s.min_ns / 1e6);
    printf("two private counters  : median %.2f ms, min %.2f ms (this machine)\n",
           t.median_ns / 1e6, t.min_ns / 1e6);
    printf("ratio shared / private: %.2f (this machine)\n", s.median_ns / t.median_ns);
    printf("totals: shared %" PRIu64 ", private %" PRIu64 ", expected %" PRIu64 "\n",
           shared_total, private_total, expected);
    printf("an uncontended atomic is cheap; sharing a written line is what costs\n");
    return (shared_total == expected && private_total == expected && distance == 64) ? 0 : 1;
}
