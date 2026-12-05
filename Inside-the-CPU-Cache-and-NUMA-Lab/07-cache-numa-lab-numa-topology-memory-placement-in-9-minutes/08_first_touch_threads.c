/* NUMA Topology and Memory Placement in 9 Minutes - slide 8: the fix: initialize where you compute (C version of 08_first_touch_threads.cpp) */
/* Build: make 08_first_touch_threads_c */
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
#include <string.h>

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

static long long sum(const char *p, size_t len) {
    long long s = 0;
    for (size_t i = 0; i < len; ++i) s += p[i];
    return s;
}

/* called through a volatile pointer so the optimizer cannot hoist the sum out of the timed loop */
static long long (*volatile timed_sum)(const char *, size_t) = sum;

/* C has no lambda captures or std::ref: each thread gets one struct with its inputs and outputs */
typedef struct {
    char *p;
    size_t len;
    long long out;       /* work: the sum */
    double best_ms;      /* read_again: the fastest pass */
    char ran_on[112];    /* read_again: where the reader ran */
} Job;

/* each worker writes its own half first: its pages land
   on its own node, then it reads them back locally */
static int work(void *arg) {
    Job *j = (Job *)arg;
    memset(j->p, 1, j->len);           /* first touch: my node */
    j->out = sum(j->p, j->len);        /* local reads */
    return 0;
}

/* one timed read pass over a half that is already placed: the fastest of five */
static int read_again(void *arg) {
    Job *j = (Job *)arg;
    j->best_ms = 1e300;
    long long total = 0;
    for (int r = 0; r < 5; ++r) {
        const double t0 = now_ns();
        total = timed_sum(j->p, j->len);
        const double t1 = now_ns();
        const double ms = (t1 - t0) / 1e6;
        if (ms < j->best_ms) j->best_ms = ms;
    }
    char at[96];
    where(at, sizeof at);
    snprintf(j->ran_on, sizeof j->ran_on, "%s%s", at,
             total == (long long)j->len ? "" : " (wrong sum)");
    return 0;
}

/* starts fn on both jobs and joins them; a thread that fails to start runs inline */
static void run_pair(thrd_start_t fn, Job *a, Job *b) {
    thrd_t ta, tb;
    const bool sa = thrd_create(&ta, fn, a) == thrd_success;
    const bool sb = thrd_create(&tb, fn, b) == thrd_success;
    if (!sa) fn(a);
    if (!sb) fn(b);
    if (sa) thrd_join(ta, NULL);
    if (sb) thrd_join(tb, NULL);
}

int main(void) {
    const size_t n = (size_t)1 << 26;                 /* 64 MiB, as on slide 7 */
    char at[96];
    where(at, sizeof at);
    printf("main runs on %s and touches nothing\n", at);

    char *buf = (char *)malloc(n);                    /* untouched */
    if (buf == NULL) {
        printf("malloc of 64 MiB failed: nothing to show\n");
        return 0;
    }
    Job ja = {buf, n / 2, 0, 0.0, ""};
    Job jb = {buf + n / 2, n / 2, 0, 0.0, ""};
    run_pair(work, &ja, &jb);                          /* ra + rb == n */
    const long long ra = ja.out, rb = jb.out;

    const bool ok = ra + rb == (long long)n;
    printf("ra %lld + rb %lld == n: %s\n", ra, rb, ok ? "yes" : "NO");

    /* the measurement of slide 7 again, now that every half was first touched by a worker */
    run_pair(read_again, &ja, &jb);
    free(buf);

    printf("  reader 0 (%s): best pass %g ms\n"
           "  reader 1 (%s): best pass %g ms\n", ja.ran_on, ja.best_ms, jb.ran_on, jb.best_ms);
    if (ja.best_ms > 0.0 && jb.best_ms > 0.0) {
        const double slow = ja.best_ms > jb.best_ms ? ja.best_ms : jb.best_ms;
        const double fast = ja.best_ms < jb.best_ms ? ja.best_ms : jb.best_ms;
        printf("slower half / faster half on this machine: %g\n", slow / fast);
    }
    printf("one node: same numbers as 07, nothing to win\n"
           "two nodes: each half now lives where its first writer ran, so a reader on that node stays\n"
           "local. Nothing pins the readers here: if the scheduler moves one, its memory stays behind.\n"
           "That is the next episode: CPU pinning\n");
    return ok ? 0 : 1;
}
