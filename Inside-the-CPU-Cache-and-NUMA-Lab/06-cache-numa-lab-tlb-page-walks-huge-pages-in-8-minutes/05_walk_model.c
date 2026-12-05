/* TLBs, Page Walks and Huge Pages in 8 Minutes - slide 5: a page walk in portable c++ (C version of 05_walk_model.cpp) */
/* Build: make 05_walk_model_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* x86-64, 4 KiB pages: 48 bit address = 9 + 9 + 9 + 9 + 12 bits */
typedef struct { unsigned l4, l3, l2, l1, offset; } Walk;

static Walk split(uint64_t va) {
    Walk w;
    w.l4 = (unsigned)(va >> 39) & 511;       /* level 4: 1 memory read */
    w.l3 = (unsigned)(va >> 30) & 511;       /* level 3: 1 memory read */
    w.l2 = (unsigned)(va >> 21) & 511;       /* level 2: 2 MiB page ends */
    w.l1 = (unsigned)(va >> 12) & 511;       /* level 1: 4 KiB page ends */
    w.offset = (unsigned)va & 4095;          /* offset: never translated */
    return w;
}
/* TLB miss: up to 4 memory reads before the data; TLB hit: 0 */

/* the inverse, to check the model: glue the five fields back together */
static uint64_t join(const Walk *w) {
    return ((uint64_t)w->l4 << 39) | ((uint64_t)w->l3 << 30) | ((uint64_t)w->l2 << 21)
         | ((uint64_t)w->l1 << 12) | (uint64_t)w->offset;
}

static void show(const char *what, uint64_t va) {
    const Walk w = split(va);
    printf("  %-22s 0x%012" PRIx64 "   l4 %3u  l3 %3u  l2 %3u  l1 %3u  offset %4u\n",
           what, va, w.l4, w.l3, w.l2, w.l1, w.offset);
}

static int g_global = 7;

int main(void) {
    /* a fixed address first, so every machine prints the same five lines */
    const uint64_t base = 0x00007f3a12345678ull;
    printf("model addresses: which index changes with the distance\n");
    show("base", base);
    show("base + 4 KiB", base + (1ull << 12));     /* next page: l1 changes */
    show("base + 2 MiB", base + (1ull << 21));     /* next level 1 table: l2 changes */
    show("base + 1 GiB", base + (1ull << 30));     /* next level 2 table: l3 changes */
    show("base + 512 GiB", base + (1ull << 39));   /* next level 3 table: l4 changes */

    /* the same address seen through a 2 MiB page: the walk ends at level 2, the offset is 21 bits */
    const Walk w = split(base);
    const uint64_t huge_offset = base & ((1ull << 21) - 1);
    printf("\nas a 2 MiB page: l4 %u  l3 %u  l2 %u  offset %" PRIu64
           " (21 bits): 3 reads instead of 4, one TLB entry instead of 512\n",
           w.l4, w.l3, w.l2, huge_offset);

    /* live addresses of this process: neighbours share the upper indexes */
    int on_stack = 1;
    int *on_heap = malloc(sizeof *on_heap);   /* C has no std::unique_ptr: free it on every path */
    if (on_heap == NULL) {
        printf("FAIL: malloc\n");
        return 1;
    }
    *on_heap = 2;
    printf("\nlive addresses of this run (they change from run to run)\n");
    show("stack variable", (uint64_t)(uintptr_t)&on_stack);
    show("heap object", (uint64_t)(uintptr_t)on_heap);
    show("global variable", (uint64_t)(uintptr_t)&g_global);
    printf("  values: %d %d %d\n", on_stack, *on_heap, g_global);
    free(on_heap);

    /* correctness: the five fields hold every one of the 48 bits */
    const uint64_t checks[] = {base, base + (1ull << 21), 0x0000000000401000ull, 0x00007fffffffffffull};
    for (size_t i = 0; i < sizeof checks / sizeof checks[0]; ++i) {
        const Walk s = split(checks[i]);
        if (join(&s) != checks[i]) {
            printf("FAIL: split and join disagree\n");
            return 1;
        }
    }
    printf("\nsplit then join gives back every address: the model holds all 48 bits\n");
    return 0;
}
