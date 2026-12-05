/* CPU Pinning and a Complete Latency Experiment - slide 13: thank you (C version of 13_while_alive.cpp) */
/* Build: make 13_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#if defined(__linux__)
#include <errno.h>
#include <sched.h>
#include <string.h>
#endif

/* ---- the imaginary tomjnet.h of the slide ---- */
/* C has no std::string: the name lives inside the object */
typedef struct { char name[80]; } Topic;
static int episodes = 0;
static bool alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static Topic next_lab_topic(void) {
    static const char *topics[] = {"Scheduler and CPU Affinity Lab: how Linux picks the next thread",
                                   "Scheduler and CPU Affinity Lab: context switches and migration",
                                   "Scheduler and CPU Affinity Lab: isolated cores and IRQ affinity"};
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

static bool pin_to_cpu(int cpu) {
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (sched_setaffinity(0, sizeof(set), &set) != 0) {
        printf("sched_setaffinity(CPU %d) refused: %s (running unpinned)\n", cpu, strerror(errno));
        return false;
    }
    printf("pinned to CPU %d\n", sched_getcpu());
    return true;
#else
    printf("this sample needs Linux: it would pin the thread to CPU %d before building the list\n", cpu);
    return false;
#endif
}
/* ---- end of tomjnet.h ---- */

/* C has no std::vector: a fixed array and a count, sized for three episodes of two topics */
#define LAB_CAP 6

int main(void) {
    pin_to_cpu(2);                          /* no migrations from here */
    Topic lab[LAB_CAP];                     /* first touch after pinning */
    size_t count = 0;
    while (alive() && count + 2 <= LAB_CAP) {
        lab[count++] = next_lab_topic();    /* Scheduler and Affinity */
        lab[count++] = viewer_request();    /* the p99.9 of the comments */
        subscribe();                        /* lifetime benefit */
    }

    printf("next on the channel:\n");
    for (size_t i = 0; i < count; ++i) printf("  %s\n", lab[i].name);
    return 0;
}
