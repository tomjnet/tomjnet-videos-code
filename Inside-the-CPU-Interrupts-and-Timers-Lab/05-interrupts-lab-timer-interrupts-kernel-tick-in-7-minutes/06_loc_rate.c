/* Timer Interrupts and the Kernel Tick in 7 Minutes - slide 6: read the loc row twice (C version of 06_loc_rate.cpp) */
/* Build: make 06_loc_rate_c
 *
 * Reads the local timer row of /proc/interrupts twice, one second apart, and prints timer interrupts per
 * second for every logical CPU. No root needed. Without /proc/interrupts (Windows, macOS) it says so and exits 0.
 */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

/* /proc/interrupts: one row per source, one column per logical CPU */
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
    return r;                /* "LOC:" local timer, "HVS:" on Hyper-V */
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

/* Two reads one second apart: the difference is the rate. */
static Row rate_per_second(const char *tag) {
    const Row warm = read_row(tag);  /* warm up read: the first open may fault in pages */
    const Row before = read_row(tag);
    sleep_one_second();
    const Row after = read_row(tag);
    Row rate = delta(&after, &before);
    while (rate.n < warm.n) rate.v[rate.n++] = 0;  /* resize to the CPU count of the warm up read */
    if (rate.n > warm.n) rate.n = warm.n;
    return rate;
}

static void print_rates(const char *tag, const Row *rate) {
    printf("row %s timer interrupts per second, this machine\n", tag);
    for (size_t cpu = 0; cpu < rate->n; ++cpu) printf("  CPU%zu: %lld\n", cpu, rate->v[cpu]);
    printf("  all CPUs: %lld\n", total(rate));
}

int main(void) {
    if (read_row("LOC:").n == 0) {
        printf("this sample needs Linux: it would print local timer interrupts per second per CPU\n"
               "from the LOC row of /proc/interrupts (about CONFIG_HZ on a busy core, a handful on an\n"
               "idle tickless core).\n");
        return 0;
    }

    const Row loc = rate_per_second("LOC:");
    print_rates("LOC:", &loc);

    if (total(&loc) == 0) {
        printf("\nLOC stands still: this kernel does not take its timer from the local APIC.\n");
        if (read_row("HVS:").n != 0) {
            printf("This is a Hyper-V guest (WSL is one): the timer arrives on the HVS row instead.\n\n");
            const Row hvs = rate_per_second("HVS:");
            print_rates("HVS:", &hvs);
        }
        printf("\nTake real numbers on real Linux hardware.\n");
    } else {
        printf("\nLOC counts every local timer interrupt: ticks plus expired hrtimers.\n"
               "Compare with the CONFIG_HZ line that 05_tick_config.sh prints.\n");
    }
    return 0;
}
