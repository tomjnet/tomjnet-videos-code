/* Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 8: two threads, one shared counter (C version of 08_shared_counter.cpp) */
/* Build: make 08_shared_counter_c
   Timings are from this machine and this run. Take them on real Linux hardware: a virtual machine may put
   both threads on one core, and then there is no second cache to fight with. */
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

/* no lambdas in C: the thread body is a function, the counter arrives through the void pointer */
static int work(void *arg) {
    atomic_ullong *shared = (atomic_ullong *)arg;
    for (int i = 0; i < kIters; ++i)
        atomic_fetch_add_explicit(shared, 1, memory_order_relaxed);
    return 0;                               /* each add needs the line in M */
}

static void two_threads(void *ctx) {        /* the line bounces: ping pong */
    thrd_t a, b;
    if (thrd_create(&a, work, ctx) != thrd_success) { fprintf(stderr, "thread start failed\n"); exit(1); }
    if (thrd_create(&b, work, ctx) != thrd_success) { fprintf(stderr, "thread start failed\n"); exit(1); }
    thrd_join(a, NULL);
    thrd_join(b, NULL);
}

/* the same number of adds from one thread: the line goes to Modified once and stays in that core */
static int solo_work(void *arg) {
    atomic_ullong *alone = (atomic_ullong *)arg;
    for (int i = 0; i < 2 * kIters; ++i)
        atomic_fetch_add_explicit(alone, 1, memory_order_relaxed);
    return 0;
}

static void one_thread(void *ctx) {
    thrd_t a;
    if (thrd_create(&a, solo_work, ctx) != thrd_success) { fprintf(stderr, "thread start failed\n"); exit(1); }
    thrd_join(a, NULL);
}

int main(void) {
    printf("logical CPUs: %ld\n", logical_cpus());

    static atomic_ullong shared = 0;        /* one line, two writers */
    BenchResult t = bench_ns(two_threads, (void *)&shared, 1, 5);
    sink((uint64_t)atomic_load(&shared));   /* exact total, no lock anywhere */

    static atomic_ullong alone = 0;
    BenchResult solo = bench_ns(one_thread, (void *)&alone, 1, 5);
    sink((uint64_t)atomic_load(&alone));

    const uint64_t expected = (uint64_t)kRuns * 2u * (uint64_t)kIters;
    const uint64_t shared_total = (uint64_t)atomic_load(&shared);
    const uint64_t alone_total = (uint64_t)atomic_load(&alone);
    const double adds = 2.0 * kIters;
    printf("two threads, one counter: median %.2f ms, min %.2f ms, %.2f ns per add (this machine)\n",
           t.median_ns / 1e6, t.min_ns / 1e6, t.median_ns / adds);
    printf("one thread, same adds   : median %.2f ms, min %.2f ms, %.2f ns per add (this machine)\n",
           solo.median_ns / 1e6, solo.min_ns / 1e6, solo.median_ns / adds);
    printf("two threads against one : %.2f times the time (this machine); below 1 would be a speed up\n",
           t.median_ns / solo.median_ns);
    printf("every add needs the line in Modified, so the two cores take turns\n");
    printf("total %" PRIu64 ", expected %" PRIu64 ": _Atomic keeps it exact, with no lock\n",
           shared_total, expected);
    return (shared_total == expected && alone_total == expected) ? 0 : 1;
}
