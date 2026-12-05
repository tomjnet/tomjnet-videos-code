/* Interrupts vs Busy Polling in 8 Minutes - slide 6: the spinning consumer (C version of 06_spinning_consumer.cpp) */
/* Build: make 06_spinning_consumer_c */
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
static inline void thrd_yield(void) { sched_yield(); }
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
#include <time.h>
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

/* The producer of every sample in this folder: bursts of 20 events, 20 us apart, then 2 ms of silence.
   taken(ctx) says the previous event was consumed, post(ctx) stamps and sends the next one.
   C has no templates or lambdas: two function pointers plus one context pointer. */
static void produce(int events, bool (*taken)(void *), void (*post)(void *), void *ctx) {
    for (int e = 0; e < events; ++e) {
        while (!taken(ctx)) thrd_yield();
        if (e % 20 == 0) {
            sleep_ms(2);                                  /* quiet: a blocking consumer would sleep */
        } else {
            const int64_t until = now_i64() + 20000;      /* inside a burst: 20 us */
            while (now_i64() < until) {}
        }
        post(ctx);
    }
}

static int cmp_i64(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

static void print_distribution(const char *name, int64_t *lat, size_t n) {
    qsort(lat, n, sizeof lat[0], cmp_i64);
    printf("%s: %d events, this machine\n", name, (int)n);
    printf("  min %" PRId64 " ns, p50 %" PRId64 " ns, p99 %" PRId64 " ns, max %" PRId64 " ns\n",
           lat[0], lat[n / 2], lat[n * 99 / 100], lat[n - 1]);
}

#define EVENTS 2000

/* busy polling: never sleeps, one core at 100 percent */
/* wake cost: one cache line moving between two cores */
static atomic_llong sent_ns;          /* 0 means no event */

static bool spin_taken(void *ctx) { (void)ctx; return atomic_load(&sent_ns) == 0; }
static void spin_post(void *ctx) { (void)ctx; atomic_store(&sent_ns, (long long)now_i64()); }  /* no system call at all */

static int producer(void *arg) {      /* added for the program: the slide shows it as a comment */
    produce(EVENTS, spin_taken, spin_post, arg);
    return 0;
}

int main(void) {
    size_t n_lat = 0;
    int64_t *lat = malloc(EVENTS * sizeof *lat);
    if (lat == NULL) { printf("out of memory\n"); return 1; }
    atomic_init(&sent_ns, 0);

    thrd_t prod;
    if (thrd_create(&prod, producer, NULL) != thrd_success) {
        printf("thrd_create failed\n");
        free(lat);
        return 1;
    }

    for (int got = 0; got < EVENTS; ++got) {
        long long sent = 0;
        while ((sent = atomic_load_explicit(&sent_ns, memory_order_acquire)) == 0) {
            /* empty on purpose: x86 spin loops put a pause here */
        }
        lat[n_lat++] = now_i64() - (int64_t)sent;         /* tens of nanoseconds */
        atomic_store_explicit(&sent_ns, 0, memory_order_release);
    }
    /* producer: atomic_store(&sent_ns, now_i64());       no system call at all */
    thrd_join(prod, NULL);

    int rc = 0;
    if (n_lat != EVENTS) {
        printf("lost events: %d of %d\n", (int)n_lat, EVENTS);
        rc = 1;
    } else {
        print_distribution("spinning consumer (atomic flag)", lat, n_lat);
        printf("no system call and no scheduler on the path: expect well under a microsecond at p50.\n"
               "the max is whatever interrupted a thread that never sleeps (timer tick, IRQ, another thread)\n");
    }
    free(lat);                        /* C has no destructor: the buffer is released by hand */
    return rc;
}
