/* Interrupts vs Busy Polling in 8 Minutes - slide 5: the blocking consumer (C version of 05_blocking_consumer.cpp) */
/* Build: make 05_blocking_consumer_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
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
            sleep_ms(2);                                  /* quiet: the consumer falls asleep */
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

/* everything the two threads share; C has no lambda capture, so one struct travels as the void * */
typedef struct {
    mtx_t m;
    cnd_t cv;
    bool ready;                       /* guarded by m */
    int64_t sent_ns;                  /* guarded by m */
} Mailbox;

static bool mb_taken(void *ctx) {
    Mailbox *mb = ctx;
    mtx_lock(&mb->m);
    bool free_slot = !mb->ready;
    mtx_unlock(&mb->m);
    return free_slot;
}

static void mb_post(void *ctx) {
    Mailbox *mb = ctx;
    mtx_lock(&mb->m);
    mb->sent_ns = now_i64();
    mb->ready = true;
    mtx_unlock(&mb->m);
    cnd_signal(&mb->cv);                                  /* wakes the sleeper */
}

static int producer(void *arg) {      /* added for the program: the slide shows it as a comment */
    produce(EVENTS, mb_taken, mb_post, arg);
    return 0;
}

int main(void) {
    static Mailbox mb;
    size_t n_lat = 0;
    int64_t *lat = malloc(EVENTS * sizeof *lat);
    if (lat == NULL) { printf("out of memory\n"); return 1; }
    if (mtx_init(&mb.m, mtx_plain) != thrd_success || cnd_init(&mb.cv) != thrd_success) {
        printf("mtx_init or cnd_init failed\n");
        free(lat);
        return 1;
    }

    thrd_t prod;
    if (thrd_create(&prod, producer, &mb) != thrd_success) {
        printf("thrd_create failed\n");
        cnd_destroy(&mb.cv);
        mtx_destroy(&mb.m);
        free(lat);
        return 1;
    }

    {
        /* blocking wait: the thread sleeps, 0 percent CPU while idle */
        /* wake cost: a system call, the scheduler, maybe a C-state exit */
        mtx_lock(&mb.m);
        for (int got = 0; got < EVENTS; ++got) {
            while (!mb.ready) cnd_wait(&mb.cv, &mb.m);    /* sleeps in the kernel */
            int64_t woke = now_i64();                     /* first line after wake */
            lat[n_lat++] = woke - mb.sent_ns;             /* microseconds, typical */
            mb.ready = false;
        }
        mtx_unlock(&mb.m);
        /* producer: mtx_lock(&m); sent_ns = now_i64(); ready = true; mtx_unlock(&m); */
        /*           cnd_signal(&cv);                     wakes the sleeper */
    }
    thrd_join(prod, NULL);

    int rc = 0;
    if (n_lat != EVENTS) {
        printf("lost events: %d of %d\n", (int)n_lat, EVENTS);
        rc = 1;
    } else {
        print_distribution("blocking consumer (condition variable)", lat, n_lat);
        printf("every response includes a notify, a scheduler wakeup and maybe a C-state exit:\n"
               "expect microseconds on real hardware, then compare with 06_spinning_consumer\n");
    }
    /* C has no destructor: the mutex, the condition variable and the buffer are released by hand */
    cnd_destroy(&mb.cv);
    mtx_destroy(&mb.m);
    free(lat);
    return rc;
}
