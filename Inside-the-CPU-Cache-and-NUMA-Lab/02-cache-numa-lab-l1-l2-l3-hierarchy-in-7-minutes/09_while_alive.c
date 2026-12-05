/* L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 9: thank you (C version of 09_while_alive.cpp) */
/* Build: make 09_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stddef.h>
#include <stdio.h>

/* The imaginary "tomjnet.h" of the slide, written out so the program builds. */
typedef struct { char name[96]; } Topic;
static int episodes = 0;
static int alive(void) { return episodes < 3; }            /* three episodes, then the demo ends */
static Topic next_cache_topic(void) {
    static const char *topics[] = {"Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops",
                                   "Cache Coherence and MESI in 8 Minutes: How Cores Share Data",
                                   "False Sharing in 7 Minutes: When Independent Threads Collide"};
    Topic t;
    snprintf(t.name, sizeof t.name, "%s", topics[episodes++]);
    return t;
}
static Topic viewer_request(void) {
    Topic t;
    snprintf(t.name, sizeof t.name, "viewer request #%d", episodes);
    return t;
}
static void subscribe(void) { printf("  subscribed to TomJNet\n"); }

int main(void) {
    Topic l1d[6];                            /* small, private, hot: C has no std::vector, a fixed array */
    size_t count = 0;
    while (alive() && count + 2 <= sizeof l1d / sizeof l1d[0]) {
        l1d[count++] = next_cache_topic();   /* next: cache lines */
        l1d[count++] = viewer_request();     /* a hit, about 1 ns */
        subscribe();                         /* never evicted */
    }

    printf("topics kept hot in l1d: %zu\n", count);
    for (size_t i = 0; i < count; ++i) printf("  way %zu: %s\n", i, l1d[i].name);
    return 0;
}
