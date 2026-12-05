/* Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 5: histograms with log buckets (C version of 05_log_histogram.cpp) */
/* Build: make 05_log_histogram_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* log2 buckets: bucket b holds [2^b, 2^(b+1)) microseconds
   16 counters cover 1 us to 65 ms, the tail stays visible */
#define NBUCKETS 16
static uint64_t buckets[NBUCKETS];

static void record(uint64_t us) {            /* O(1), no allocation */
    size_t b = 0;
    while (us > 1 && b + 1 < NBUCKETS) {
        us >>= 1;                            /* floor(log2(us)) */
        ++b;
    }
    ++buckets[b];                            /* one cache line touched */
}

/* fixed-seed xorshift64 in place of std::mt19937: the counts differ from the C++ run */
static uint64_t rng_state = 9;
static uint64_t rng(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

int main(void) {
    /* a model of a wakeup latency run, fixed seed: a body at 3 to 8 us, a periodic disturbance
       every 97 samples (hundreds of us) and a rare one every 10007 samples (milliseconds) */
    const uint64_t n = 100000;
    for (uint64_t i = 1; i <= n; ++i) {
        uint64_t us = 3 + rng() % 6;
        if (i % 97 == 0) us += 100 + rng() % 400;
        if (i % 10007 == 0) us += 5000 + rng() % 20000;
        record(us);
    }

    printf("%" PRIu64 " modelled samples in %d counters (%zu bytes, %zu cache lines)\n\n",
           n, NBUCKETS, sizeof buckets, (sizeof buckets + 63) / 64);
    uint64_t total = 0;
    for (size_t b = 0; b < NBUCKETS; ++b) {
        total += buckets[b];
        if (buckets[b] == 0) continue;
        printf("  bucket %2zu  [%5u, %5u) us  %6" PRIu64 " samples\n",
               b, 1u << b, 2u << b, buckets[b]);
    }
    printf("\nlinear 1 us buckets would need 65536 counters for the same range\n");

    /* edge cases: 0 and 1 land in bucket 0, anything past the range is clamped into the last bucket */
    uint64_t before[NBUCKETS];
    memcpy(before, buckets, sizeof buckets);
    record(0);
    record(1);
    record((uint64_t)1 << 40);
    int ok = total == n && buckets[0] == before[0] + 2 && buckets[15] == before[15] + 1;
    printf(ok ? "check: PASS (every sample counted once, out of range values clamped)\n" : "check: FAIL\n");
    return ok ? 0 : 1;
}
