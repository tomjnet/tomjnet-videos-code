/* False Sharing in 7 Minutes: When Independent Threads Collide - slide 5: one keyword: alignas(64) (C version of 05_aligned_counters.cpp) */
/* Build: make 05_aligned_counters_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#pragma warning(disable : 4324)      /* structure padded due to alignment: that padding is the lesson */
#endif

#include <inttypes.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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

/* std::thread::hardware_concurrency: one call per operating system, 0 when unknown */
#if defined(__linux__)
#include <unistd.h>
static unsigned hardware_threads(void) {
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    return n > 0 ? (unsigned)n : 0u;
}
#elif defined(_WIN32)
static unsigned hardware_threads(void) {
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    return (unsigned)si.dwNumberOfProcessors;
}
#else
static unsigned hardware_threads(void) { return 0u; }
#endif

typedef struct {                     /* slide 3: a and b in one cache line */
    atomic_ullong a;
    atomic_ullong b;
} Counters;

/* Same counters, same threads: each one starts its own 64 B line. */
typedef struct {
    _Alignas(64) atomic_ullong a;
    _Alignas(64) atomic_ullong b;
} Padded;

/* C has no templates or lambdas: hammer takes pointers to the two counters of either layout */
typedef struct { atomic_ullong *counter; int n; } Job;

static int bump(void *arg) {
    Job *j = (Job *)arg;
    for (int i = 0; i < j->n; ++i) atomic_fetch_add(j->counter, 1);
    return 0;
}

typedef struct { atomic_ullong *a; atomic_ullong *b; int n; } Pair;

static void hammer(void *ctx) {      /* slide 4: one thread per counter, no lock */
    Pair *p = (Pair *)ctx;
    Job j1 = { p->a, p->n };
    Job j2 = { p->b, p->n };
    thrd_t t1, t2;
    if (thrd_create(&t1, bump, &j1) != thrd_success) { bump(&j1); bump(&j2); return; }
    if (thrd_create(&t2, bump, &j2) != thrd_success) bump(&j2);
    else thrd_join(t2, NULL);
    thrd_join(t1, NULL);
}

static void describe(const char *name, size_t size, const void *a, const void *b) {
    uintptr_t pa = (uintptr_t)a;
    uintptr_t pb = (uintptr_t)b;
    printf("%s: sizeof %zu, distance %" PRIu64 ", same 64 B line = %d\n", name, size,
           (uint64_t)(pb - pa), (int)(pa / 64 == pb / 64));
}

int main(void) {
    Counters one_line;
    atomic_init(&one_line.a, 0);
    atomic_init(&one_line.b, 0);
    Pair p1 = { &one_line.a, &one_line.b, 1000000 };
    BenchResult r = bench_ns(hammer, &p1, 1, 9);
    sink((uint64_t)(atomic_load(&one_line.a) + atomic_load(&one_line.b)));

    Padded own_lines;                /* sizeof 128, distance 64 */
    atomic_init(&own_lines.a, 0);
    atomic_init(&own_lines.b, 0);
    Pair p2 = { &own_lines.a, &own_lines.b, 1000000 };
    BenchResult r2 = bench_ns(hammer, &p2, 1, 9);
    printf("ratio = %g\n", r.median_ns / r2.median_ns);
    sink((uint64_t)(atomic_load(&own_lines.a) + atomic_load(&own_lines.b)));

    describe("Counters", sizeof(Counters), (const void *)&one_line.a, (const void *)&one_line.b);
    describe("Padded  ", sizeof(Padded), (const void *)&own_lines.a, (const void *)&own_lines.b);
    printf("hardware threads: %u\n", hardware_threads());
    printf("median of 9 runs, two threads, 1000000 increments each, this machine:\n");
    printf("  one shared line : %g ms\n", r.median_ns / 1e6);
    printf("  one line each   : %g ms\n", r2.median_ns / 1e6);
    printf("a ratio near 1 means the two threads ran on one physical core (hyperthreads share L1)\n");
    printf("or on a virtual machine that shares cores: repeat on real hardware\n");

    const uint64_t expected = 10ull * 1000000ull;            /* 1 warm up run plus 9 timed runs */
    if ((uint64_t)atomic_load(&one_line.a) != expected || (uint64_t)atomic_load(&one_line.b) != expected ||
        (uint64_t)atomic_load(&own_lines.a) != expected || (uint64_t)atomic_load(&own_lines.b) != expected) {
        printf("FAIL: the two layouts must count the same\n");
        return 1;
    }
    printf("both layouts counted %" PRIu64 " per counter: same semantics, different layout\n", expected);
    return 0;
}
