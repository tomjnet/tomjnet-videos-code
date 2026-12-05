/* CPU Pinning and a Complete Latency Experiment - slide 9: pinned against unpinned (C version of 09_pinned_vs_unpinned.cpp) */
/* Build: make 09_pinned_vs_unpinned_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__linux__)
#include <errno.h>
#include <sched.h>
#include <string.h>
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

/* ---- timing: now_ns() replaces std::chrono::steady_clock ---- */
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

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* the code under test of slide 6: 64 dependent reads at fixed seed positions; n must be a power of two.
   The C++ thread_local becomes a position owned by the caller: each run's thread starts its own from the seed. */
#define SEED 0x9E3779B97F4A7C15ULL
static uint64_t work(const uint64_t *data, size_t n, uint64_t *pos) {
    uint64_t sum = 0;
    for (int hop = 0; hop < 64; ++hop) {
        uint64_t v = data[(size_t)((*pos >> 40) & (uint64_t)(n - 1))];
        sum += v;
        *pos = (*pos + v) * 6364136223846793005ULL + 1442695040888963407ULL;
    }
    return sum;
}

static bool pin_to_cpu(int cpu) {
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (sched_setaffinity(0, sizeof(set), &set) != 0) {
        printf("sched_setaffinity(CPU %d) refused: %s"
               " (this run stays unpinned; with that CPU available its tail would shrink)\n",
               cpu, strerror(errno));
        return false;
    }
    return true;
#else
    printf("this sample needs Linux: it would pin this run to CPU %d"
           " with sched_setaffinity; here both runs are unpinned\n", cpu);
    return false;
#endif
}

static int current_cpu(void) {
#if defined(__linux__)
    return sched_getcpu();
#else
    return -1;
#endif
}

typedef struct {
    double p50, p99, p999, max;
    int cpu_changes;           /* CPU changes seen between iterations; -1: the OS does not tell us */
    bool pinned;
} Report;

/* C has no lambda capture: the thread gets one struct with its input (cpu) and its output (report) */
typedef struct { int cpu; Report r; int ok; } Experiment;

#define SAMPLES 100000

/* The whole recipe in its own thread: pin (or not), allocate, first touch, warm up, measure, sort. */
static int runner(void *arg) {
    Experiment *e = arg;
    Report *r = &e->r;
    if (e->cpu >= 0) r->pinned = pin_to_cpu(e->cpu);           /* 1 pin */
    size_t n = (size_t)1 << 20;
    uint64_t *data = malloc(n * sizeof *data);                  /* 2 allocate after pinning */
    double *ns = malloc(SAMPLES * sizeof *ns);
    if (data == NULL || ns == NULL) { free(data); free(ns); return 0; }
    for (size_t i = 0; i < n; ++i) data[i] = i;                /* 3 first touch */
    uint64_t pos = SEED;
    for (int i = 0; i < 1000; ++i) sink(work(data, n, &pos));  /* 4 warm up */
    int last_cpu = current_cpu();
    int changes = 0;
    for (size_t i = 0; i < SAMPLES; ++i) {                      /* 5 time each call */
        if ((i & 255u) == 0 && last_cpu >= 0) {                 /* outside the timed region, every 256 calls */
            int now = current_cpu();
            if (now != last_cpu) { ++changes; last_cpu = now; }
        }
        double t0 = now_ns();
        sink(work(data, n, &pos));
        double t1 = now_ns();
        ns[i] = t1 - t0;
    }
    qsort(ns, SAMPLES, sizeof ns[0], cmp_double);               /* 6 sort, report */
    double last = (double)(SAMPLES - 1);
    r->p50 = ns[(size_t)(0.50 * last)];
    r->p99 = ns[(size_t)(0.99 * last)];
    r->p999 = ns[(size_t)(0.999 * last)];
    r->max = ns[SAMPLES - 1];
    if (last_cpu >= 0) r->cpu_changes = changes;
    free(ns);
    free(data);
    e->ok = 1;
    return 0;
}

static Report run_experiment(int cpu, bool *ok) {
    Experiment e = { cpu, { 0, 0, 0, 0, -1, false }, 0 };
    thrd_t t;
    if (thrd_create(&t, runner, &e) != thrd_success) { *ok = false; return e.r; }
    thrd_join(t, NULL);
    if (!e.ok) *ok = false;
    return e.r;
}

static void print_row(const char *name, const Report *r) {
    printf("%-10s%10.0f%10.0f%10.0f%12.0f", name, r->p50, r->p99, r->p999, r->max);
    if (r->cpu_changes >= 0) printf("%8d\n", r->cpu_changes);
    else printf("%8s\n", "n/a");
}

int main(void) {
    printf("nanoseconds per call of work, 100000 samples per run, this machine\n");

    /* Same work, same sizes, two runs: only the pinning changes.
       Each run is its own thread: affinity belongs to a thread. */
    bool ok = true;
    Report free_run = run_experiment(-1, &ok);   /* the scheduler decides */
    Report pinned   = run_experiment(2, &ok);    /* pin, allocate, touch, time */
    if (!ok) { printf("could not start a run (thread or memory)\n"); return 1; }

    printf("%-10s%10s%10s%10s%12s%8s\n", "run", "p50", "p99", "p99.9", "max", "moves");
    print_row("unpinned", &free_run);            /* p50 p99 p99.9 max */
    print_row("pinned",   &pinned);
    /* Medians are often close: most iterations hit a warm L1 anyway.
       Tails differ: after a migration L1 and L2 are cold, so a few
       iterations pay a burst of misses. Print the ratio, never assert. */
    printf("p99.9 ratio, this machine: %.2f\n", free_run.p999 / pinned.p999);

    printf("moves = CPU changes seen between iterations (checked every 256 calls, outside the timed region)\n");
    if (!pinned.pinned) printf("the second run could not pin itself, so both rows are unpinned runs\n");
    printf("an idle machine shows a ratio near 1: load it (another busy program) and run again;\n"
           "a virtual machine or WSL adds its own jitter to both rows, so take the numbers on real hardware\n");
    return 0;
}
