/* Interrupts vs Busy Polling in 8 Minutes - slide 8: measuring p50, p99 and cpu time (C version of 08_measure.cpp) */
/* Build: make 08_measure_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

/* ---- threads: C11 <threads.h>; MinGW lacks it, so map the calls onto pthreads ---- */
#if defined(__MINGW32__)
#include <pthread.h>
#include <sched.h>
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
/* the C11 mutex and condition variable, mapped the same way (inline: unused ones cost no warning) */
typedef pthread_mutex_t mtx_t;
typedef pthread_cond_t cnd_t;
enum { mtx_plain = 0 };
static inline void thrd_yield(void) { sched_yield(); }
static inline int mtx_init(mtx_t *m, int type) { (void)type; return pthread_mutex_init(m, NULL) == 0 ? thrd_success : thrd_error; }
static inline int mtx_lock(mtx_t *m) { return pthread_mutex_lock(m) == 0 ? thrd_success : thrd_error; }
static inline int mtx_unlock(mtx_t *m) { return pthread_mutex_unlock(m) == 0 ? thrd_success : thrd_error; }
static inline void mtx_destroy(mtx_t *m) { pthread_mutex_destroy(m); }
static inline int cnd_init(cnd_t *c) { return pthread_cond_init(c, NULL) == 0 ? thrd_success : thrd_error; }
static inline int cnd_signal(cnd_t *c) { return pthread_cond_signal(c) == 0 ? thrd_success : thrd_error; }
static inline int cnd_wait(cnd_t *c, mtx_t *m) { return pthread_cond_wait(c, m) == 0 ? thrd_success : thrd_error; }
static inline void cnd_destroy(cnd_t *c) { pthread_cond_destroy(c); }
#else
#include <threads.h>
#endif

/* ---- timing: now_ns of the canonical harness, plus a millisecond sleep ---- */
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static double now_ns(void) {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1e9 / (double)f.QuadPart;
}
static void sleep_ms(int ms) { Sleep((DWORD)ms); }
#else
static double now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}
static void sleep_ms(int ms) {
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
    thrd_sleep(&ts, NULL);
}
#endif
static int64_t now_i64(void) { return (int64_t)now_ns(); }

/* CPU time of the calling thread only. clock() adds the producer thread; this one isolates the consumer. */
static double thread_cpu_ms(void) {
#if defined(__linux__)
    struct timespec ts = { 0, 0 };
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0) {
        return 1000.0 * (double)ts.tv_sec + (double)ts.tv_nsec / 1e6;
    }
#endif
    return -1.0;                                  /* this number needs Linux */
}

/* The producer: bursts of 20 events, 20 us apart, then 2 ms of silence. The same traffic for every strategy.
   C has no templates or lambdas: two function pointers plus one context pointer. */
static void produce(int events, bool (*taken)(void *), void (*post)(void *), void *ctx) {
    for (int e = 0; e < events; ++e) {
        while (!taken(ctx)) thrd_yield();
        if (e % 20 == 0) {
            sleep_ms(2);
        } else {
            const int64_t until = now_i64() + 20000;
            while (now_i64() < until) {}
        }
        post(ctx);
    }
}

typedef enum { STRATEGY_BLOCKING, STRATEGY_SPINNING, STRATEGY_HYBRID } Strategy;

static double g_consumer_cpu_ms = -1.0;           /* written by run(), read by report() */

/* One mailbox for the three consumers: an atomic stamp (0 means no event) plus a mutex and a condition
   variable for the ones that sleep. The producer always stores under the mutex, so no wakeup is lost. */
typedef struct {
    mtx_t m;
    cnd_t cv;
    atomic_llong sent_ns;
    Strategy strategy;
    int events;
} Mailbox;

static bool mb_taken(void *ctx) {
    Mailbox *mb = ctx;
    return atomic_load(&mb->sent_ns) == 0;
}

static void mb_post(void *ctx) {
    Mailbox *mb = ctx;
    if (mb->strategy == STRATEGY_SPINNING) {
        atomic_store(&mb->sent_ns, (long long)now_i64());          /* no system call at all */
    } else {
        mtx_lock(&mb->m);
        atomic_store(&mb->sent_ns, (long long)now_i64());
        mtx_unlock(&mb->m);
        cnd_signal(&mb->cv);
    }
}

static int producer(void *arg) {
    Mailbox *mb = arg;
    produce(mb->events, mb_taken, mb_post, mb);
    return 0;
}

/* fills lat (room for events samples) and returns how many it recorded, or -1 when setup failed */
static int run(Strategy strategy, int events, int64_t *lat) {
    static Mailbox mb;
    int n_lat = 0;
    const int64_t spin_budget_ns = strategy == STRATEGY_HYBRID ? 50000 : 0;
    atomic_init(&mb.sent_ns, 0);
    mb.strategy = strategy;
    mb.events = events;
    if (mtx_init(&mb.m, mtx_plain) != thrd_success) { printf("mtx_init failed\n"); return -1; }
    if (cnd_init(&mb.cv) != thrd_success) { printf("cnd_init failed\n"); mtx_destroy(&mb.m); return -1; }

    thrd_t prod;
    if (thrd_create(&prod, producer, &mb) != thrd_success) {
        printf("thrd_create failed\n");
        cnd_destroy(&mb.cv);
        mtx_destroy(&mb.m);
        return -1;
    }

    const double cpu_before = thread_cpu_ms();
    for (int got = 0; got < events; ++got) {
        long long sent = 0;
        if (strategy == STRATEGY_SPINNING) {
            while ((sent = atomic_load_explicit(&mb.sent_ns, memory_order_acquire)) == 0) {}
        } else {
            const int64_t give_up = now_i64() + spin_budget_ns;    /* blocking: a budget of zero */
            while (spin_budget_ns > 0 && (sent = atomic_load(&mb.sent_ns)) == 0 && now_i64() < give_up) {}
            if (sent == 0) {
                mtx_lock(&mb.m);
                while (atomic_load(&mb.sent_ns) == 0) cnd_wait(&mb.cv, &mb.m);
                sent = atomic_load(&mb.sent_ns);
                mtx_unlock(&mb.m);
            }
        }
        lat[n_lat++] = now_i64() - (int64_t)sent;
        atomic_store_explicit(&mb.sent_ns, 0, memory_order_release);
    }
    const double cpu_after = thread_cpu_ms();
    thrd_join(prod, NULL);
    g_consumer_cpu_ms = cpu_before < 0.0 ? -1.0 : cpu_after - cpu_before;
    /* C has no destructor: the mutex and the condition variable are released by hand */
    cnd_destroy(&mb.cv);
    mtx_destroy(&mb.m);
    return n_lat;
}

static void report(const char *name, int64_t p50, int64_t p99, double cpu_ms) {
    printf("%-10s p50 %9" PRId64 " ns   p99 %9" PRId64 " ns   clock() %8.1f ms   consumer thread ",
           name, p50, p99, cpu_ms);
    if (g_consumer_cpu_ms < 0.0) printf("n/a (needs Linux)\n");
    else printf("%8.1f ms\n", g_consumer_cpu_ms);
}

static int cmp_i64(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

#define EVENTS 2000

int main(void) {
    typedef struct { Strategy strategy; const char *name; } Case;
    const Case cases[] = {{STRATEGY_BLOCKING, "blocking"}, {STRATEGY_SPINNING, "spinning"}, {STRATEGY_HYBRID, "hybrid"}};
    int64_t *lat = malloc(EVENTS * sizeof *lat);
    if (lat == NULL) { printf("out of memory\n"); return 1; }

    printf("2000 events per strategy, bursts of 20, this machine\n");
    bool ok = true;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        const Strategy strategy = cases[i].strategy;
        const char *name = cases[i].name;

        /* one run per strategy: 2000 events, then the distribution */
        clock_t cpu0 = clock();                   /* CPU time, all threads */
        int n = run(strategy, EVENTS, lat);       /* response times in ns */
        clock_t cpu1 = clock();
        if (n <= 0) { ok = false; continue; }
        qsort(lat, (size_t)n, sizeof lat[0], cmp_i64);
        int64_t p50 = lat[n / 2];                 /* the typical wake */
        int64_t p99 = lat[n * 99 / 100];          /* the tail */
        double cpu_ms = 1000.0 * (double)(cpu1 - cpu0) / CLOCKS_PER_SEC;
        report(name, p50, p99, cpu_ms);           /* compare all three */

        ok = ok && n == EVENTS;
    }

#if defined(_WIN32)
    printf("note: on Windows clock() is wall clock time, not CPU time; read the CPU columns on Linux\n");
#else
    printf("clock() is the CPU time of the whole process (producer plus consumer);\n"
           "the last column is the consumer alone: near zero when it sleeps, the whole run when it spins\n");
#endif
    printf("expect: blocking in microseconds, spinning in nanoseconds, hybrid with the p50 of the\n"
           "spinner and the p99 of the blocker. Never trust one run: repeat it and compare distributions\n");
    free(lat);
    return ok ? 0 : 1;
}
