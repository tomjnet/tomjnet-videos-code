/* Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 7: alignment: one object, one line (C version of 07_alignment.cpp) */
/* Build: make 07_alignment_c */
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

/* ---- timing harness: the C twin of bench_ns and sink ---- */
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

typedef struct { double min_ns; double median_ns; } BenchResult;

static int cmp_double(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* warm up, repeat, keep the minimum and the median; at most 64 repeats */
static BenchResult bench_ns(void (*f)(void *), void *ctx, int warmup, int repeats) {
    double samples[64];
    if (repeats > 64) repeats = 64;
    for (int i = 0; i < warmup; ++i) f(ctx);
    for (int i = 0; i < repeats; ++i) {
        double t0 = now_ns();
        f(ctx);
        samples[i] = now_ns() - t0;
    }
    qsort(samples, (size_t)repeats, sizeof samples[0], cmp_double);
    BenchResult r = { samples[0], samples[repeats / 2] };
    return r;
}

/* cache lines one object touches, from its offset inside a buffer */
static size_t lines_touched(size_t offset, size_t size) {
    return (offset + size - 1) / 64 - offset / 64 + 1;
}
typedef struct { uint64_t seq; double px[7]; } Tick;   /* 64 bytes */
static _Alignas(64) Tick book[1024];    /* each Tick starts a line */

_Static_assert(sizeof(Tick) == 64, "the slide counts on a 64 byte record");

/* Random reads of 64 byte records packed back to back from `shift` bytes after a line boundary.
   Every read copies the whole record out with memcpy (no unaligned pointer is ever dereferenced). */
static uint64_t read_records(const unsigned char *base, size_t shift,
                             const uint32_t *order, size_t reads) {
    uint64_t total = 0;
    for (size_t k = 0; k < reads; ++k) {
        uint64_t words[8];
        memcpy(words, base + shift + (size_t)order[k] * 64, sizeof(words));
        for (size_t j = 0; j < 8; ++j) total += words[j];
    }
    return total;
}

static void fill_records(unsigned char *base, size_t shift, size_t count) {
    for (size_t r = 0; r < count; ++r) {
        uint64_t words[8];
        for (size_t j = 0; j < 8; ++j) words[j] = (uint64_t)(r * 8 + j);
        memcpy(base + shift + r * 64, words, sizeof(words));
    }
}

/* the C++ lambdas captured these by reference; here they travel in a context struct */
typedef struct {
    const unsigned char *base;
    size_t shift;
    const uint32_t *order;
    size_t reads;
    uint64_t sum;
} Reader;

static void run_reads(void *ctx) {
    Reader *r = ctx;
    r->sum = read_records(r->base, r->shift, r->order, r->reads);
    sink(r->sum);
}

/* fixed-seed xorshift64: the C stand-in for std::mt19937 (the order differs from the C++ run) */
static uint64_t rng_state = 64;
static uint64_t rng(void) {
    uint64_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    rng_state = x;
    return x;
}

int main(void) {
    uintptr_t addr = (uintptr_t)&book[1];
    size_t at = (size_t)(addr % 64);                  /* 0: aligned, 1 line */
    size_t packed = lines_touched(60, sizeof(Tick));  /* 2 lines */

    book[1].seq = 1;
    printf("sizeof(Tick) = %u, alignof(book) = 64, &book[1] %% 64 = %u, seq %u\n",
           (unsigned)sizeof(Tick), (unsigned)at, (unsigned)book[1].seq);
    printf("lines_touched(0, 64)  = %u   aligned record: one line\n", (unsigned)lines_touched(0, 64));
    printf("lines_touched(60, 64) = %u   packed at offset 60: two lines\n", (unsigned)packed);
    printf("lines_touched(60, 4)  = %u   an int in the last 4 bytes still fits\n", (unsigned)lines_touched(60, 4));
    printf("lines_touched(62, 4)  = %u   an int at offset 62 straddles\n", (unsigned)lines_touched(62, 4));

    /* the measurement: the same records, read in the same random order, aligned and then shifted by 60 bytes */
    const size_t count = (size_t)1 << 19;             /* 512K records of 64 bytes: 32 MiB */
    const size_t reads = (size_t)1 << 17;             /* 128K random reads per run */
    unsigned char *raw = malloc(count * 64 + 192);
    uint32_t *order = malloc(count * sizeof *order);
    int rc = 0;
    if (raw == NULL || order == NULL) {
        printf("FAILED: out of memory\n");
        rc = 1;
        goto done;
    }
    size_t skew = 0;                                  /* bytes to the first line boundary inside raw */
    while (((uintptr_t)(raw + skew) % 64) != 0) ++skew;
    unsigned char *base = raw + skew;

    for (size_t i = 0; i < count; ++i) order[i] = (uint32_t)i;
    for (size_t i = count - 1; i > 0; --i) {
        size_t j = (size_t)(rng() % (i + 1));
        uint32_t t = order[i];
        order[i] = order[j];
        order[j] = t;
    }

    Reader al = { base, 0, order, reads, 0 };
    Reader st = { base, 60, order, reads, 0 };

    fill_records(base, 0, count);
    const BenchResult aligned = bench_ns(run_reads, &al, 2, 9);
    fill_records(base, 60, count);
    const BenchResult straddle = bench_ns(run_reads, &st, 2, 9);

    const double per = (double)reads;
    printf("random record reads, offset 0  (1 line each):  median %g ns per record, this machine\n",
           aligned.median_ns / per);
    printf("random record reads, offset 60 (2 lines each): median %g ns per record, this machine\n",
           straddle.median_ns / per);
    printf("straddling against aligned: %gx, this machine\n", straddle.median_ns / aligned.median_ns);

    if (al.sum != st.sum) {
        printf("FAILED: the two layouts returned different data\n");
        rc = 1;
    }
done:
    free(order);                     /* C has no std::vector destructor: free on every path */
    free(raw);
    return rc;
}
