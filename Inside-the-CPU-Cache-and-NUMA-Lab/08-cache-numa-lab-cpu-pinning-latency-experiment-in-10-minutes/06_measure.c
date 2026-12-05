/* CPU Pinning and a Complete Latency Experiment - slide 6: warm up, then 100000 timed iterations (C version of 06_measure.cpp) */
/* Build: make 06_measure_c
   This program never pins itself: it is the unpinned run that 11_perf_stat.sh counts, alone and under taskset. */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__linux__)
#include <sched.h>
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

/* The code under test: 64 dependent reads. The next position depends on the value just read, so the CPU
   cannot overlap the reads; the positions come from a fixed seed, so every run does the same work.
   n must be a power of two. One thread here, so a static local plays the role of thread_local. */
static uint64_t work(const uint64_t *data, size_t n) {
    static uint64_t pos = 0x9E3779B97F4A7C15ULL;  /* fixed seed */
    uint64_t sum = 0;
    for (int hop = 0; hop < 64; ++hop) {
        uint64_t v = data[(size_t)((pos >> 40) & (uint64_t)(n - 1))];
        sum += v;
        pos = (pos + v) * 6364136223846793005ULL + 1442695040888963407ULL;
    }
    return sum;
}

static int current_cpu(void) {
#if defined(__linux__)
    return sched_getcpu();
#else
    return -1;
#endif
}

#define SAMPLES 100000

int main(void) {
    size_t n = (size_t)1 << 20;                              /* 8 MiB, as on slide 4 */
    /* C has no std::unique_ptr or std::vector: malloc both, free both before returning */
    uint64_t *data = malloc(n * sizeof *data);
    double *ns = malloc(SAMPLES * sizeof *ns);               /* allocated before timing */
    if (data == NULL || ns == NULL) { free(data); free(ns); printf("out of memory\n"); return 1; }
    for (size_t i = 0; i < n; ++i) data[i] = i;             /* first touch */
    int cpu_before = current_cpu();

    /* Warm up, then time every iteration on its own: keep all samples. */
    for (int i = 0; i < 1000; ++i) sink(work(data, n));   /* not recorded */
    for (size_t i = 0; i < SAMPLES; ++i) {
        double t0 = now_ns();               /* about 25 ns */
        sink(work(data, n));                /* 64 dependent reads */
        double t1 = now_ns();
        ns[i] = t1 - t0;
    }
    /* Timed region: no allocation, no printing, no system call. */

    int cpu_after = current_cpu();
    double fastest = ns[0], slowest = ns[0];
    for (size_t i = 1; i < SAMPLES; ++i) {
        if (ns[i] < fastest) fastest = ns[i];
        if (ns[i] > slowest) slowest = ns[i];
    }
    printf("samples kept: %d (one per call of work)\n", SAMPLES);
    printf("fastest %.0f ns, slowest %.0f ns, this machine\n", fastest, slowest);
    printf("slowest / fastest = %.0f: one number cannot describe this, 07_percentiles does\n",
           fastest > 0 ? slowest / fastest : 0.0);
    if (cpu_before >= 0) {
        printf("started on CPU %d, ended on CPU %d (not pinned: the scheduler is free to move it)\n",
               cpu_before, cpu_after);
    } else {
        printf("on Linux this also prints the CPU at the start and at the end of the run\n");
    }
    free(ns);
    free(data);
    return 0;
}
