/* False Sharing in 7 Minutes: When Independent Threads Collide - slide 9: thank you (C version of 09_while_alive.cpp) */
/* Build: make 09_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/* The imaginary tomjnet.h of the slide; C has no std::string, the names are string literals. */
typedef struct { const char *name; } Topic;
static int episodes = 0;
static bool alive(void) { return episodes < 3; }            /* three episodes, then the demo ends */
static Topic next_cache_numa_topic(void) {
    static const char *topics[] = {"TLBs, page walks and huge pages", "NUMA topology and memory placement",
                                   "CPU pinning and a complete latency experiment"};
    Topic t = { topics[episodes++] };
    return t;
}
static void watch(const Topic *t) { printf("watching: %s\n", t->name); }
static void subscribe(void) { printf("  subscribed to TomJNet\n"); }

int main(void) {
    _Alignas(64) atomic_long views;  /* its own cache line */
    atomic_init(&views, 0);
    while (alive()) {
        Topic t = next_cache_numa_topic();
        watch(&t);                   /* TLBs, page walks, huge pages */
        atomic_fetch_add(&views, 1); /* no neighbour, no bounce */
        subscribe();                 /* lifetime benefit */
    }

    uintptr_t p = (uintptr_t)&views;
    printf("views = %ld, offset inside its cache line = %d\n", (long)atomic_load(&views), (int)(p % 64));
    return 0;
}
