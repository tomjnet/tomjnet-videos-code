/* Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes - slide 5: pointer chasing: build the chain (C version of 05_build_chain.cpp) */
/* Build: make 05_build_chain_c */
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
#include <string.h>

/* fixed-seed generator: C has no std::mt19937, so the hops differ from the C++ run */
static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

/* one cycle through every slot, in random order (Sattolo shuffle) */
/* next[i] is the slot to visit after i: 4 bytes per slot; the caller frees */
static uint32_t *make_chain(size_t slots) {
    uint32_t *next = malloc(slots * sizeof *next);
    if (next == NULL) return NULL;
    for (size_t i = 0; i < slots; ++i) next[i] = (uint32_t)i;
    uint64_t rng = 42;                          /* fixed seed: same work */
    for (size_t i = slots - 1; i > 0; --i) {
        size_t j = (size_t)(splitmix64(&rng) % i);   /* j < i: one single cycle */
        uint32_t t = next[i];
        next[i] = next[j];
        next[j] = t;
    }
    return next;                                /* no pattern to prefetch */
}

/* the ordinary shuffle, for contrast: j <= i allows a slot to keep itself, so the result has several cycles */
static uint32_t *make_plain_shuffle(size_t slots) {
    uint32_t *next = malloc(slots * sizeof *next);
    if (next == NULL) return NULL;
    for (size_t i = 0; i < slots; ++i) next[i] = (uint32_t)i;
    uint64_t rng = 42;
    for (size_t i = slots - 1; i > 0; --i) {
        size_t j = (size_t)(splitmix64(&rng) % (i + 1));
        uint32_t t = next[i];
        next[i] = next[j];
        next[j] = t;
    }
    return next;
}

typedef struct { size_t count; size_t shortest; size_t from_zero; } Cycles;

static Cycles count_cycles(const uint32_t *next, size_t n) {
    Cycles c = { 0, n, 0 };
    char *seen = calloc(n, 1);
    if (seen == NULL) return c;                 /* count 0: the caller reports the failure */
    for (size_t start = 0; start < n; ++start) {
        if (seen[start]) continue;
        size_t len = 0;
        for (size_t i = start; !seen[i]; i = next[i]) {
            seen[i] = 1;
            ++len;
        }
        ++c.count;
        if (len < c.shortest) c.shortest = len;
        if (start == 0) c.from_zero = len;
    }
    free(seen);
    return c;
}

int main(void) {
    const size_t slots = ((size_t)16 << 10) / sizeof(uint32_t);   /* 16 KiB of 4 byte slots */
    int rc = 1;
    uint32_t *next = make_chain(slots);
    uint32_t *plain_next = make_plain_shuffle(slots);
    uint32_t *again = make_chain(slots);
    if (next == NULL || plain_next == NULL || again == NULL) {
        printf("FAIL: out of memory\n");
        goto done;                              /* C has no destructor: one cleanup label frees all */
    }

    printf("chain of %u slots, %u KiB\n", (unsigned)slots, (unsigned)(slots * sizeof(uint32_t) / 1024));
    printf("first hops from slot 0:");
    uint32_t i = 0;
    for (int h = 0; h < 8; ++h) {
        printf(" %u ->", (unsigned)i);
        i = next[i];
    }
    printf(" %u\n", (unsigned)i);

    Cycles sattolo = count_cycles(next, slots);
    printf("Sattolo shuffle (j < i):  %u cycle, the walk from slot 0 visits %u of %u slots\n",
           (unsigned)sattolo.count, (unsigned)sattolo.from_zero, (unsigned)slots);

    Cycles plain = count_cycles(plain_next, slots);
    printf("plain shuffle  (j <= i): %u cycles, shortest %u, the walk from slot 0 visits only %u slots\n",
           (unsigned)plain.count, (unsigned)plain.shortest, (unsigned)plain.from_zero);
    printf("a short cycle fits in the cache by accident and hides the level we want to measure\n");

    int same = memcmp(again, next, slots * sizeof *next) == 0;   /* C has no vector ==: compare the bytes */
    printf("fixed seed: a second build is %s\n", same ? "identical" : "DIFFERENT");

    int ok = sattolo.count == 1 && sattolo.from_zero == slots && same;
    if (!ok) printf("FAIL: the chain is not one single cycle\n");
    rc = ok ? 0 : 1;

done:
    free(again);
    free(plain_next);
    free(next);
    return rc;
}
