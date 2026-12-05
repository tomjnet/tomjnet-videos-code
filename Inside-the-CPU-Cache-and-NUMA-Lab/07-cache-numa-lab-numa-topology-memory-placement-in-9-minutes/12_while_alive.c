/* NUMA Topology and Memory Placement in 9 Minutes - slide 12: thank you (C version of 12_while_alive.cpp) */
/* Build: make 12_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* the imaginary tomjnet.h of the slide */
/* C has no std::string: the name lives inside the object */
typedef struct { char name[64]; } Topic;
static int episodes = 0;
static bool alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static Topic next_cpp_topic(void) {
    static const char *topics[] = {"CPU pinning with sched_setaffinity",
                                   "a complete latency experiment: p50, p99, p99.9",
                                   "the Scheduler and CPU Affinity Lab"};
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

/* C has no std::vector: a fixed array plus a count, first touched here on the stack */
#define CAP 8
typedef struct { Topic items[CAP]; size_t count; } TopicList;
static bool push_back(TopicList *v, Topic t) {
    if (v->count == CAP) return false;
    v->items[v->count++] = t;
    return true;
}

int main(void) {
    TopicList local = {0};                   /* first touched here */
    while (alive()) {
        push_back(&local, next_cpp_topic()); /* CPU pinning is next */
        push_back(&local, viewer_request()); /* stays on my node */
        subscribe();                         /* lifetime benefit */
    }

    printf("topics queued on my node:\n");
    for (size_t i = 0; i < local.count; ++i) printf("  %s\n", local.items[i].name);
    return 0;
}
