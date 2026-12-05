/* TLBs, Page Walks and Huge Pages in 8 Minutes - slide 7: madvise(madv_hugepage): ask for 2 mib pages (C version of 07_madvise_huge.cpp) */
/* Build: make 07_madvise_huge_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__)
#include <errno.h>
#include <sys/mman.h>
#endif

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

#if defined(__linux__)
/* "AnonHugePages:  260096 kB" of this process, or -1 when the file or the line is missing */
static long anon_huge_kb(void) {
    FILE *in = fopen("/proc/self/smaps_rollup", "r");
    if (in == NULL) return -1;
    char line[256];
    long kb = -1;
    while (fgets(line, sizeof line, in) != NULL) {
        if (sscanf(line, "AnonHugePages: %ld", &kb) == 1) break;
        kb = -1;
    }
    fclose(in);
    return kb;
}

/* the first line of the THP switch, without its newline, or "not available" */
static void thp_switch(char *out, size_t size) {
    FILE *in = fopen("/sys/kernel/mm/transparent_hugepage/enabled", "r");
    if (in == NULL || fgets(out, (int)size, in) == NULL) {
        snprintf(out, size, "not available");
    } else {
        out[strcspn(out, "\n")] = '\0';
    }
    if (in != NULL) fclose(in);
}
#endif

/* fixed-seed generator in place of std::mt19937{42}: the shuffle differs from the C++ run */
static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9e3779b97f4a7c15ull);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    return z ^ (z >> 31);
}

enum { kBytes = 256u << 20, kPage = 4096, kPages = kBytes / kPage };

/* the lambda's captures, spelled out: the page order and the buffer */
typedef struct { const uint32_t *order; size_t count; const unsigned char *p; } TouchCtx;

static void touch(void *ctx) {
    const TouchCtx *c = ctx;
    uint64_t sum = 0;
    for (size_t i = 0; i < c->count; ++i) sum += c->p[(size_t)c->order[i] * kPage];
    sink(sum);
}

int main(void) {
    /* the workload of slide 6: one byte per random page over 256 MiB, fixed seed */
    const size_t count = kPages;
    uint32_t *order = malloc(count * sizeof *order);
    if (order == NULL) {
        printf("no memory for the page order\n");
        return 0;
    }
    for (size_t i = 0; i < count; ++i) order[i] = (uint32_t)i;
    uint64_t seed = 42;
    for (size_t i = count - 1; i > 0; --i) {                   /* Fisher Yates */
        const size_t j = (size_t)(splitmix64(&seed) % (i + 1));
        const uint32_t t = order[i];
        order[i] = order[j];
        order[j] = t;
    }
    const double pages = (double)count;
    int rc = 0;

#if defined(__linux__)
    (void)anon_huge_kb();                         /* warm up read: opening a /proc file allocates by itself */
    char thp[256];
    thp_switch(thp, sizeof thp);
    printf("transparent_hugepage/enabled: %s\n\n", thp);

    /* baseline: the same mapping, but the kernel is told NOT to use huge pages, so the comparison is
       honest even where the THP switch is set to always */
    void *base = mmap(NULL, kBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED) {
        printf("mmap: %s\n", strerror(errno));
        printf("no 256 MiB to map here: on real hardware you would see both timings and their ratio\n");
        goto done;
    }
    if (madvise(base, kBytes, MADV_NOHUGEPAGE) != 0) printf("madvise(MADV_NOHUGEPAGE): %s\n", strerror(errno));
    memset(base, 1, kBytes);                      /* first touch: 65536 page faults */
    const long base_huge_kb = anon_huge_kb();
    TouchCtx normal_ctx = { order, count, base };
    const BenchResult normal = bench_ns(touch, &normal_ctx, 3, 21);
    munmap(base, kBytes);

    /* same buffer, but ask for transparent huge pages before first touch */
    void *p = mmap(NULL, kBytes, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {                        /* not on the slide: never touch a failed mapping */
        printf("mmap: %s\n", strerror(errno));
        goto done;
    }
    if (madvise(p, kBytes, MADV_HUGEPAGE) != 0)   /* may be refused: */
        printf("madvise: %s\n", strerror(errno)); /* print and continue */
    memset(p, 1, kBytes);   /* first touch: 128 faults, not 65536 */
    const long huge_kb = anon_huge_kb();          /* how much of the process really sits on 2 MiB pages */
    TouchCtx huge_ctx = { order, count, p };
    const BenchResult huge = bench_ns(touch, &huge_ctx, 3, 21);
    /* 2 MiB pages: 128 translations cover it, the walk has 3 levels */
    munmap(p, kBytes);

    printf("  4 KiB pages (MADV_NOHUGEPAGE): median %.2f ns per touch, min %.2f ns, AnonHugePages %ld kB (this machine)\n",
           normal.median_ns / pages, normal.min_ns / pages, base_huge_kb);
    printf("  2 MiB pages (MADV_HUGEPAGE)  : median %.2f ns per touch, min %.2f ns, AnonHugePages %ld kB (this machine)\n",
           huge.median_ns / pages, huge.min_ns / pages, huge_kb);
    printf("  ratio                        : %.2fx (this machine)\n\n", normal.median_ns / huge.median_ns);
    if (huge_kb <= 0) {
        printf("the kernel handed out no huge pages (THP set to never, or no contiguous 2 MiB free):\n"
               "the ratio is then about 1. With huge pages the random touch is often 1.5 to 3 times faster.\n");
    } else {
        printf("%ld huge pages back the buffer: %u translations instead of %u.\n"
               "Take the timing on real Linux hardware: a virtual machine adds a second level of translation.\n",
               huge_kb / 2048, (unsigned)(kBytes / (2u << 20)), (unsigned)count);
    }
    const uint64_t expected = 48u * (uint64_t)count;
#else
    /* no madvise here: run the same workload on the normal pages of this system, so the number to beat is visible */
    unsigned char *buffer = malloc(kBytes);
    if (buffer == NULL) {
        printf("no 256 MiB to allocate here: on real hardware you would see the time per touch\n");
        goto done;
    }
    memset(buffer, 1, kBytes);
    TouchCtx ctx = { order, count, buffer };
    const BenchResult normal = bench_ns(touch, &ctx, 3, 21);
    free(buffer);
    printf("  normal pages: median %.2f ns per touch, min %.2f ns (this machine)\n",
           normal.median_ns / pages, normal.min_ns / pages);
    printf("this sample needs Linux: it would map the same 256 MiB with madvise(MADV_HUGEPAGE) and print the\n"
           "time per touch with 2 MiB pages (128 translations instead of %u) and the ratio\n", (unsigned)count);
    const uint64_t expected = 24u * (uint64_t)count;
#endif

    /* correctness: every pass adds exactly one per page, whatever the page size underneath */
    if (g_sink != expected) {
        printf("FAIL: checksum %" PRIu64 ", expected %" PRIu64 "\n", (uint64_t)g_sink, expected);
        rc = 1;
        goto done;
    }
    printf("checksum ok: %" PRIu64 " touches\n", expected);

done:   /* C has no destructor: one exit frees the page order */
    free(order);
    return rc;
}
