/* Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 3: spatial and temporal locality (C version of 03_locality.cpp) */
/* Build: make 03_locality_c */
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

/* fixed-seed xorshift64: the C stand-in for std::mt19937 (the cycle differs from the C++ run) */
static uint64_t rng_state = 12345;
static uint64_t rng(void) {
    uint64_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rng_state = x;
    return x;
}

int main(void) {
    const size_t n = (size_t)1 << 22;                    /* 4M elements: 16 MiB of int, far beyond L1 and L2 */
    int *v = malloc(n * sizeof *v);
    int hot[1024] = {0};                                  /* 4 KiB: 64 cache lines */
    size_t *next = malloc(n * sizeof *next);
    int rc = 0;
    if (v == NULL || next == NULL) {
        printf("FAILED: out of memory\n");
        rc = 1;
        goto done;
    }
    for (size_t i = 0; i < n; ++i) v[i] = 1;

    /* one cycle through all n slots in random order (Sattolo shuffle, fixed seed): the pointer chase */
    for (size_t i = 0; i < n; ++i) next[i] = i;
    for (size_t i = n - 1; i > 0; --i) {
        size_t j = (size_t)(rng() % i);
        size_t t = next[i];
        next[i] = next[j];
        next[j] = t;
    }
    size_t p = 0;

    double t0 = now_ns();
    /* spatial locality: neighbours share a line, 16 ints per 64 bytes */
    long long sum = 0;
    for (size_t i = 0; i < n; ++i)
        sum += v[i];                  /* 1 cache line per 16 elements */
    const double spatial_ns = (now_ns() - t0) / (double)n;

    t0 = now_ns();
    /* temporal locality: the same few lines again and again */
    for (int pass = 0; pass < 100; ++pass)
        for (size_t i = 0; i < 1024; ++i)
            hot[i] += 1;              /* 4 KiB stays in L1: 64 lines */
    const double temporal_ns = (now_ns() - t0) / (100.0 * 1024.0);

    t0 = now_ns();
    /* neither: every hop lands on a line nobody touched before */
    for (size_t i = 0; i < n; ++i) p = next[p];  /* 1 miss per hop */
    const double chase_ns = (now_ns() - t0) / (double)n;

    printf("spatial  (sum of 4M ints, in order):      sum %lld, %g ns per element, this machine\n",
           sum, spatial_ns);
    printf("temporal (100 passes over 4 KiB):         hot[0] %d, %g ns per element, this machine\n",
           hot[0], temporal_ns);
    printf("neither  (4M hops through 32 MiB):        ends at %llu, %g ns per hop, this machine\n",
           (unsigned long long)p, chase_ns);
    printf("chase against sum: %gx per element, this machine\n", chase_ns / spatial_ns);
    printf("the compiler may vectorize the first two loops; the chase cannot start hop k+1 before hop k ends\n");

    /* correctness: the cycle visits every slot once, so n hops from 0 come back to 0 */
    if (sum != (long long)n || hot[0] != 100 || p != 0) {
        printf("FAILED: a loop did not do the work the slide describes\n");
        rc = 1;
    }
done:
    free(next);                       /* C has no destructor: every buffer is freed by hand */
    free(v);
    return rc;
}
