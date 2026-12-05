/* TLBs, Page Walks and Huge Pages in 8 Minutes - slide 4: translation reach: entries times page size (C version of 04_reach.cpp) */
/* Build: make 04_reach_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

/* translation reach = TLB entries x page size */
/* C has no constexpr function: a macro keeps the checks at compile time */
#define KiB ((uint64_t)1024)
#define MiB (1024 * KiB)
#define GiB (1024 * MiB)
#define REACH(entries, page) ((uint64_t)(entries) * (page))
_Static_assert(REACH(64, 4 * KiB) == 256 * KiB, "L1 TLB, 4 KiB");
_Static_assert(REACH(64, 2 * MiB) == 128 * MiB, "same, 2 MiB");
_Static_assert(REACH(1536, 4 * KiB) == 6 * MiB, "L2 TLB, typical");

static uint64_t reach(uint64_t entries, uint64_t page) { return entries * page; }

/* writes "4 KiB", "2 MiB" or "1 GiB" into out */
static void human(uint64_t bytes, char *out, size_t size) {
    if (bytes >= GiB && bytes % GiB == 0) snprintf(out, size, "%" PRIu64 " GiB", bytes / GiB);
    else if (bytes >= MiB && bytes % MiB == 0) snprintf(out, size, "%" PRIu64 " MiB", bytes / MiB);
    else snprintf(out, size, "%" PRIu64 " KiB", bytes / KiB);
}

typedef struct { const char *tlb; uint64_t entries; uint64_t page; } Row;

int main(void) {
    /* typical entry counts: yours differ per CPU and per page size (cpuid -1 | grep -i tlb lists them) */
    const Row rows[] = {
        {"first level TLB ", 64, 4 * KiB},
        {"second level TLB", 1536, 4 * KiB},
        {"first level TLB ", 64, 2 * MiB},
        {"second level TLB", 1536, 2 * MiB},
        {"second level TLB", 1536, 1 * GiB},
    };
    const uint64_t working_set = 256 * MiB;   /* the buffer of slides 6 and 7 */

    printf("translation reach = entries x page size (typical entry counts)\n\n");
    printf("  TLB                 entries   page      reach      covers 256 MiB?\n");
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const Row *r = &rows[i];
        const uint64_t bytes = reach(r->entries, r->page);
        char page_text[32], reach_text[32];   /* room for any uint64_t plus " KiB" */
        human(r->page, page_text, sizeof page_text);
        human(bytes, reach_text, sizeof reach_text);
        printf("  %s  %8" PRIu64 "   %7s   %8s   %s\n", r->tlb, r->entries, page_text, reach_text,
               bytes >= working_set ? "yes" : "no: page walks");
    }

    printf("\ntranslations the 256 MiB working set needs:\n");
    printf("  4 KiB pages: %" PRIu64 "\n", working_set / (4 * KiB));
    printf("  2 MiB pages: %" PRIu64 "\n", working_set / (2 * MiB));
    printf("  ratio      : %" PRIu64 " times fewer with huge pages\n", (2 * MiB) / (4 * KiB));
    return 0;
}
