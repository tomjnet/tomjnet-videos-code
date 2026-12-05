/* TSC, HPET and Hardware Time Sources in 8 Minutes - slide 11: thank you (C version of 11_while_alive.cpp) */
/* Build: make 11_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdbool.h>
#include <stdio.h>

/* the imaginary tomjnet.h of the slide */
typedef struct { char name[64]; } Topic;
static int episodes = 0;
static bool alive(void) { return episodes < 3; }              /* three episodes, then the demo ends */
static Topic next_cpp_topic(void) {
    static const char *topics[] = {"clock_gettime: measuring short events correctly",
                                   "interrupts vs busy polling",
                                   "jitter and tail latency: a measurement lab"};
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
    Topic timeline[6];                        /* ordered by TSC; C has no growing vector */
    size_t count = 0;
    while (alive()) {
        timeline[count++] = next_cpp_topic(); /* clock_gettime is next */
        timeline[count++] = viewer_request(); /* stamped in 20 ns */
        subscribe();                          /* lifetime benefit */
    }

    printf("topics on the timeline:\n");
    for (size_t i = 0; i < count; ++i) printf("  %s\n", timeline[i].name);
    return 0;
}
