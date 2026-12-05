/* False Sharing in 7 Minutes: When Independent Threads Collide - slide 3: adjacent counters in one struct (C version of 03_adjacent_counters.cpp) */
/* Build: make 03_adjacent_counters_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <inttypes.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>

/* Two independent counters, declared next to each other. */
typedef struct {
    atomic_ullong a;                 /* only thread 1 writes a */
    atomic_ullong b;                 /* only thread 2 writes b */
} Counters;

int main(void) {
    Counters c;
    atomic_init(&c.a, 0);
    atomic_init(&c.b, 0);
    uintptr_t pa = (uintptr_t)&c.a;
    uintptr_t pb = (uintptr_t)&c.b;
    printf("sizeof(Counters) = %zu\n", sizeof(Counters));                     /* 16 */
    printf("distance a to b  = %" PRIu64 " bytes\n", (uint64_t)(pb - pa));   /* 8 */
    printf("same 64 B line   = %d\n", (int)(pa / 64 == pb / 64));

    /* The same test on the numbers behind it: line number and offset inside the line. */
    printf("\n");
    printf("a: line %" PRIu64 ", offset %" PRIu64 "\n", (uint64_t)(pa / 64), (uint64_t)(pa % 64));
    printf("b: line %" PRIu64 ", offset %" PRIu64 "\n", (uint64_t)(pb / 64), (uint64_t)(pb % 64));
    if (pa / 64 == pb / 64)
        printf("one cache line holds both counters: a write to a invalidates b on the other core\n");
    else
        printf("this run placed the struct across a line boundary (offset 56): rare, run it again\n");

    /* Neighbours do not need a struct: two small globals or two small heap blocks are often neighbours too. */
    static atomic_ullong g1;         /* static storage starts at zero */
    static atomic_ullong g2;
    uintptr_t p1 = (uintptr_t)&g1;
    uintptr_t p2 = (uintptr_t)&g2;
    printf("\ntwo separate statics: distance %" PRIu64 " bytes, same line = %d\n",
           (uint64_t)(p1 > p2 ? p1 - p2 : p2 - p1), (int)(p1 / 64 == p2 / 64));
    return 0;
}
