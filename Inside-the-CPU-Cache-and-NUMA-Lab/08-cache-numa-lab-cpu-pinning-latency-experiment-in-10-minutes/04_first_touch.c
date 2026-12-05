/* CPU Pinning and a Complete Latency Experiment - slide 4: pin first, then allocate and first touch (C version of 04_first_touch.cpp) */
/* Build: make 04_first_touch_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if defined(__linux__)
#include <errno.h>
#include <sched.h>
#include <string.h>
#include <sys/resource.h>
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

static bool pin_to_cpu(int cpu) {
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (sched_setaffinity(0, sizeof(set), &set) != 0) {
        printf("sched_setaffinity(CPU %d) refused: %s"
               " (running unpinned; with that CPU available the thread would stay on it)\n",
               cpu, strerror(errno));
        return false;
    }
    printf("pinned to CPU %d\n", sched_getcpu());
    return true;
#else
    printf("this sample needs Linux: it would pin the thread to CPU %d"
           " before allocating; the first touch timing below still runs\n", cpu);
    return false;
#endif
}

/* minor page faults of this process so far; -1 where the counter does not exist */
static long minor_faults(void) {
#if defined(__linux__)
    struct rusage usage = {0};
    if (getrusage(RUSAGE_SELF, &usage) != 0) return -1;
    return usage.ru_minflt;
#else
    return -1;
#endif
}

int main(void) {
    printf("first touch experiment\n");                    /* warms up the stream before the baseline */
    long faults_before = minor_faults();
    double t0 = now_ns();

    /* Order matters: pin first, allocate second, touch third. */
    pin_to_cpu(2);                          /* slide 3 */
    size_t n = (size_t)1 << 20;             /* 1 M of uint64_t: 8 MiB */
    /* C has no std::unique_ptr: malloc here, free before every return */
    uint64_t *data = malloc(n * sizeof *data);
    if (data == NULL) { printf("out of memory\n"); return 1; }
    /* Virtual addresses only so far: no physical page exists yet. */
    for (size_t i = 0; i < n; ++i) {
        data[i] = i;                        /* first touch: page fault, */
    }                                       /* page lands on my NUMA node */
    /* 2048 pages of 4 KiB, all local to CPU 2: a miss costs about
       100 ns, not the 1.5x to 2x of a page on the remote node. */

    double first_ms = (now_ns() - t0) / 1e6;
    long faults_after = minor_faults();

    uint64_t sum = 0;
    double t1 = now_ns();                   /* C has no lambda: the timed loop sits inline */
    for (size_t i = 0; i < n; ++i) {
        data[i] = data[i] + 1;              /* same pages again: they exist now */
        sum += data[i];
    }
    double second_ms = (now_ns() - t1) / 1e6;

    printf("buffer: %zu MiB = %zu pages of 4 KiB\n",
           n * sizeof(uint64_t) / (1024 * 1024), n * sizeof(uint64_t) / 4096);
    printf("first pass  (allocate + first touch): %g ms, this machine\n", first_ms);
    printf("second pass (pages already mapped):   %g ms, this machine\n", second_ms);
    if (faults_before >= 0 && faults_after >= 0) {
        printf("minor page faults during the first pass: about %ld\n"
               "  near 2048: one fault per 4 KiB page; far fewer: transparent huge pages served 2 MiB at a time\n",
               faults_after - faults_before);
    } else {
        printf("on Linux this also prints the minor page faults of the first pass (getrusage)\n");
    }
    printf("checksum %" PRIu64 "\n", sum);
    printf("every one of those pages was placed on the NUMA node of the CPU that ran the first pass\n");
    free(data);
    return 0;
}
