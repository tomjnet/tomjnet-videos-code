/* Timer Interrupts and the Kernel Tick in 7 Minutes - slide 7: idle against a spinning thread (C version of 07_idle_vs_spin.cpp) */
/* Build: make 07_idle_vs_spin_c
 *
 * Samples the local timer row of /proc/interrupts across one idle second and across one second with a
 * spinning thread, then prints both per CPU. Without /proc/interrupts (Windows, macOS) it says so and exits 0.
 */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdatomic.h>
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

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static void sleep_one_second(void) { Sleep(1000); }
#else
#include <time.h>
static void sleep_one_second(void) {
    struct timespec ts = {1, 0};
    nanosleep(&ts, NULL);
}
#endif

enum { MAX_CPUS = 1024, LINE_MAX_LEN = 16384 };

/* C has no std::vector: a fixed array plus an explicit count */
typedef struct { long long v[MAX_CPUS]; size_t n; } Row;

static Row read_row(const char *tag) {
    static char line[LINE_MAX_LEN];
    Row r;
    r.n = 0;
    FILE *f = fopen("/proc/interrupts", "r");
    if (f == NULL) return r;  /* no such file: an empty row */
    while (fgets(line, sizeof line, f) != NULL) {
        char t[64];
        int used = 0;
        if (sscanf(line, "%63s%n", t, &used) != 1 || strcmp(t, tag) != 0) continue;
        const char *p = line + used;
        for (;;) {  /* one per CPU; stops at the text that names the source */
            char *end = NULL;
            long long n = strtoll(p, &end, 10);
            if (end == p || r.n == MAX_CPUS) break;
            r.v[r.n++] = n;
            p = end;
        }
    }
    fclose(f);
    return r;
}

static Row delta(const Row *after, const Row *before) {
    Row d;
    d.n = 0;
    for (size_t i = 0; i < after->n && i < before->n; ++i) d.v[d.n++] = after->v[i] - before->v[i];
    return d;
}

static long long total(const Row *r) {
    long long sum = 0;
    for (size_t i = 0; i < r->n; ++i) sum += r->v[i];
    return sum;
}

static void report(const char *tag, const Row *idle, const Row *busy) {
    printf("row %s timer interrupts in one second, this machine\n", tag);
    size_t hot = 0;
    for (size_t cpu = 0; cpu < idle->n && cpu < busy->n; ++cpu) {
        printf("  CPU%zu: idle %lld, with the spinner %lld\n", cpu, idle->v[cpu], busy->v[cpu]);
        if (busy->v[cpu] - idle->v[cpu] > busy->v[hot] - idle->v[hot]) hot = cpu;
    }
    printf("  all CPUs: idle %lld, with the spinner %lld\n", total(idle), total(busy));
    if (busy->n != 0 && idle->n != 0) {
        printf("  biggest rise: CPU%zu (+%lld): the core that ran the spinner most of the second\n",
               hot, busy->v[hot] - idle->v[hot]);
    }
}

/* C has no lambda: the spinner is a thread function that polls a flag passed through void * */
static int spin(void *arg) {
    atomic_bool *stop = (atomic_bool *)arg;
    while (!atomic_load(stop)) {}   /* one core at 100 percent */
    return 0;
}

/* One idle second, then one second with a spinning thread; returns 0 when the thread could not start */
static int measure(const char *tag, Row *idle, Row *busy) {
    Row before = read_row(tag);
    sleep_one_second();                      /* idle: NO_HZ stops the tick */
    Row after = read_row(tag);
    *idle = delta(&after, &before);
    atomic_bool stop;
    atomic_init(&stop, false);
    thrd_t spinner;
    if (thrd_create(&spinner, spin, (void *)&stop) != thrd_success) {
        printf("thrd_create failed: no spinning thread\n");
        return 0;
    }
    before = read_row(tag);
    sleep_one_second();                      /* a busy core keeps its tick */
    after = read_row(tag);
    *busy = delta(&after, &before);
    atomic_store(&stop, true);
    thrd_join(spinner, NULL);                /* compare idle[i] and busy[i] */
    return 1;
}

/* The same experiment for another row (the Hyper-V timer row of a WSL guest). */
static void experiment(const char *tag) {
    static Row idle, busy;
    if (measure(tag, &idle, &busy)) report(tag, &idle, &busy);
}

int main(void) {
    if (read_row("LOC:").n == 0) {   /* this first call is also the warm up read */
        printf("this sample needs Linux: it would print the LOC row of /proc/interrupts per CPU for an\n"
               "idle second and for a second with a spinning thread (the busy core climbs to about\n"
               "CONFIG_HZ, tickless idle cores stay near zero).\n");
        return 0;
    }

    static Row idle, busy;
    if (!measure("LOC:", &idle, &busy)) return 0;
    report("LOC:", &idle, &busy);

    if (total(&idle) == 0 && total(&busy) == 0) {
        printf("\nLOC stands still: this kernel does not take its timer from the local APIC.\n");
        if (read_row("HVS:").n != 0) {
            printf("This is a Hyper-V guest (WSL is one): the same experiment on the HVS row.\n\n");
            experiment("HVS:");
        }
        printf("\nTake real numbers on real Linux hardware.\n");
    } else {
        printf("\nThe thread is not pinned: if the rise is split across two cores, run it under\n"
               "taskset -c 2. On a core listed in nohz_full the busy count falls to about 1.\n");
    }
    return 0;
}
