/* NUMA Topology and Memory Placement in 9 Minutes - slide 7: the first touch bug (C version of 07_first_touch_main.cpp) */
/* Build: make 07_first_touch_main_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- threads: C11 <threads.h>; MinGW lacks it, so map the calls onto pthreads ---- */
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
/* the C11 mutex, mapped the same way (inline: unused ones cost no warning) */
typedef pthread_mutex_t mtx_t;
enum { mtx_plain = 0 };
static inline int mtx_init(mtx_t *m, int type) { (void)type; return pthread_mutex_init(m, NULL) == 0 ? thrd_success : thrd_error; }
static inline int mtx_lock(mtx_t *m) { return pthread_mutex_lock(m) == 0 ? thrd_success : thrd_error; }
static inline int mtx_unlock(mtx_t *m) { return pthread_mutex_unlock(m) == 0 ? thrd_success : thrd_error; }
static inline void mtx_destroy(mtx_t *m) { pthread_mutex_destroy(m); }
#else
#include <threads.h>
#endif

/* ---- timing: now_ns of the canonical harness ---- */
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

#if defined(__linux__)
#include <sched.h>

/* true when the cpulist text ("0-15,32-47") contains that logical CPU */
static bool list_has_cpu(const char *list, int cpu) {
    const char *p = list;
    while (*p != '\0' && *p != '\n') {
        char *end = NULL;
        const long first = strtol(p, &end, 10);
        if (end == p) break;
        long last = first;
        p = end;
        if (*p == '-') {
            last = strtol(p + 1, &end, 10);
            p = end;
        }
        if (first <= cpu && cpu <= last) return true;
        if (*p == ',') ++p;
    }
    return false;
}

/* where the calling thread runs right now: logical CPU from sched_getcpu, node from sysfs */
static void where(char *out, size_t cap) {
    const int cpu = sched_getcpu();
    if (cpu < 0) { snprintf(out, cap, "cpu unknown"); return; }
    for (int n = 0; n < 64; ++n) {
        char path[128], list[512];
        snprintf(path, sizeof path, "/sys/devices/system/node/node%d/cpulist", n);
        FILE *f = fopen(path, "r");
        if (f == NULL) break;
        if (fgets(list, sizeof list, f) == NULL) list[0] = '\0';
        fclose(f);
        if (list_has_cpu(list, cpu)) { snprintf(out, cap, "cpu %d, node %d", cpu, n); return; }
    }
    snprintf(out, cap, "cpu %d, node unknown", cpu);
}
#else
static void where(char *out, size_t cap) { snprintf(out, cap, "cpu and node unknown: needs Linux"); }
#endif

static mtx_t g_print;
static atomic_int g_slot;
static double g_best_ms[2] = {0.0, 0.0};
static long long g_sum[2] = {0, 0};

static long long sum(const char *p, size_t len) {
    long long s = 0;
    for (size_t i = 0; i < len; ++i) s += p[i];
    return s;
}

/* called through a volatile pointer so the optimizer cannot hoist the sum out of the timed loop */
static long long (*volatile timed_sum)(const char *, size_t) = sum;

/* C has no lambda capture: the thread gets its half through a pointer to this struct */
typedef struct { const char *p; size_t len; } Half;

/* sums one half five times, keeps the fastest pass and says where the thread ran */
static int sum_half(void *arg) {
    const Half *h = (const Half *)arg;
    const int slot = atomic_fetch_add(&g_slot, 1);
    double best = 1e300;
    long long total = 0;
    for (int r = 0; r < 5; ++r) {
        const double t0 = now_ns();
        total = timed_sum(h->p, h->len);
        const double t1 = now_ns();
        const double ms = (t1 - t0) / 1e6;
        if (ms < best) best = ms;
    }
    g_best_ms[slot] = best;
    g_sum[slot] = total;
    char at[96];
    where(at, sizeof at);
    mtx_lock(&g_print);
    printf("  worker %d (%s): sum %lld, best pass %g ms\n", slot, at, total, best);
    mtx_unlock(&g_print);
    return 0;
}

int main(void) {
    char at[96];
    where(at, sizeof at);
    printf("main runs on %s and touches every page first\n", at);

    /* malloc only reserves addresses: no page has a node yet */
    const size_t n = (size_t)1 << 26;                 /* 64 MiB */
    char *buf = (char *)malloc(n);
    if (buf == NULL) {
        printf("malloc of 64 MiB failed: nothing to show\n");
        return 0;
    }
    if (mtx_init(&g_print, mtx_plain) != thrd_success) {
        printf("mtx_init failed: nothing to show\n");
        free(buf);
        return 0;
    }
    /* BUG: main touches every page, so every page lands on
       the node where main runs: first touch */
    memset(buf, 1, n);
    /* a worker on the other socket now reads remote memory */
    Half ha = {buf, n / 2};                             /* local */
    Half hb = {buf + n / 2, n / 2};                     /* remote */
    thrd_t a, b;
    const bool started_a = thrd_create(&a, sum_half, &ha) == thrd_success;
    const bool started_b = thrd_create(&b, sum_half, &hb) == thrd_success;
    if (started_a) thrd_join(a, NULL);
    if (started_b) thrd_join(b, NULL);
    mtx_destroy(&g_print);
    free(buf);

    const bool ok = g_sum[0] + g_sum[1] == (long long)n;
    printf("check: the two sums add up to n: %s\n", ok ? "yes" : "NO");
    if (g_best_ms[0] > 0.0 && g_best_ms[1] > 0.0) {
        const double slow = g_best_ms[0] > g_best_ms[1] ? g_best_ms[0] : g_best_ms[1];
        const double fast = g_best_ms[0] < g_best_ms[1] ? g_best_ms[0] : g_best_ms[1];
        printf("slower half / faster half on this machine: %g\n", slow / fast);
    }
    printf("one node (WSL, a laptop): both halves are local, the ratio stays near 1\n"
           "two nodes: a worker that runs on the other node reads every page across the link,\n"
           "typically 1.3 to 2 times slower. The threads are not pinned here: force the remote case\n"
           "with 09_numactl_bind.sh, and see the next episode for pinning\n");
    return ok ? 0 : 1;
}
