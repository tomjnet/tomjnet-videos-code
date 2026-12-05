/* False Sharing in 7 Minutes: When Independent Threads Collide - slide 6: throughput and the tail (C version of 06_batch_tail.cpp) */
/* Build: make 06_batch_tail_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#pragma warning(disable : 4324)      /* structure padded due to alignment: that padding is the lesson */
#endif

#include <inttypes.h>
#include <stdatomic.h>
#include <stdbool.h>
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

/* ---- timing: now_ns() is the C twin of steady_clock ---- */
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

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

typedef struct {                     /* a and b in one cache line */
    atomic_ullong a;
    atomic_ullong b;
} Counters;

typedef struct {                     /* one cache line per counter */
    _Alignas(64) atomic_ullong a;
    _Alignas(64) atomic_ullong b;
} Padded;

/* the noisy neighbour: keeps writing b until told to stop */
typedef struct { atomic_ullong *b; atomic_bool stop; } Noisy;

static int noisy_run(void *arg) {
    Noisy *n = (Noisy *)arg;
    while (!atomic_load(&n->stop)) atomic_fetch_add(n->b, 1);
    return 0;
}

/* Tail: 1000 increments per sample while a neighbour keeps writing. */
/* C has no std::vector: the caller passes the buffer and its length */
static void batch_ns(atomic_ullong *a, atomic_ullong *b, double *ns, size_t samples) {
    Noisy n;
    n.b = b;
    atomic_init(&n.stop, false);
    thrd_t noisy;
    bool started = thrd_create(&noisy, noisy_run, &n) == thrd_success;
    if (!started) printf("could not start the neighbour thread: timing without it\n");
    for (size_t s = 0; s < samples; ++s) {
        double t0 = now_ns();        /* one steady interval around the batch */
        for (int i = 0; i < 1000; ++i) atomic_fetch_add(a, 1);
        ns[s] = now_ns() - t0;
    }
    atomic_store(&n.stop, true);
    if (started) thrd_join(noisy, NULL);
    qsort(ns, samples, sizeof ns[0], cmp_double);   /* read p50, p99, p99.9, max */
}

static double pct(const double *sorted, size_t n, double q) {
    size_t i = (size_t)(q * (double)(n - 1));
    return sorted[i];
}

static void report(const char *name, const double *ns, size_t n) {
    printf("%-18s%10.1f%10.1f%10.1f%10.1f\n", name, pct(ns, n, 0.50) / 1000.0, pct(ns, n, 0.99) / 1000.0,
           pct(ns, n, 0.999) / 1000.0, ns[n - 1] / 1000.0);
}

int main(void) {
    const size_t samples = 5000;     /* 5000 batches of 1000 increments per layout */
    double *shared = malloc(samples * sizeof *shared);
    double *padded = malloc(samples * sizeof *padded);
    if (shared == NULL || padded == NULL) {
        printf("out of memory\n");
        free(shared);
        free(padded);
        return 1;
    }

    Counters one_line;
    Padded own_lines;
    atomic_init(&one_line.a, 0);
    atomic_init(&one_line.b, 0);
    atomic_init(&own_lines.a, 0);
    atomic_init(&own_lines.b, 0);
    batch_ns(&one_line.a, &one_line.b, shared, 200);    /* warm up: threads, pages, caches */
    batch_ns(&own_lines.a, &own_lines.b, padded, 200);
    const uint64_t warm = 200ull * 1000ull;

    batch_ns(&one_line.a, &one_line.b, shared, samples);
    batch_ns(&own_lines.a, &own_lines.b, padded, samples);

    printf("nanoseconds per increment (batch time / 1000), this machine:\n");
    printf("%-18s%10s%10s%10s%10s\n", "layout", "p50", "p99", "p99.9", "max");
    report("one shared line", shared, samples);
    report("one line each", padded, samples);
    printf("p50 ratio = %.1f\n", pct(shared, samples, 0.50) / pct(padded, samples, 0.50));
    printf("with padding the neighbour is invisible: what is left in the tail is the operating system\n");
    printf("equal rows mean both threads shared one physical core, or a virtual machine: use real hardware\n");
    free(shared);                    /* C has no destructor: free before every return */
    free(padded);

    const uint64_t expected = warm + (uint64_t)samples * 1000ull;
    if ((uint64_t)atomic_load(&one_line.a) != expected || (uint64_t)atomic_load(&own_lines.a) != expected) {
        printf("FAIL: the measured counter lost an increment\n");
        return 1;
    }
    printf("measured counter = %" PRIu64 " in both layouts, neighbour wrote %" PRIu64 " and %" PRIu64 " times\n",
           expected, (uint64_t)atomic_load(&one_line.b), (uint64_t)atomic_load(&own_lines.b));
    return 0;
}
