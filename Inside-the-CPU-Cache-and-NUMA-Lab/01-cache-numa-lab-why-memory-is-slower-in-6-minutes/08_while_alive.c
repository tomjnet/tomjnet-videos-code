/* Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes - slide 8: thank you (C version of 08_while_alive.cpp) */
/* Build: make 08_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdio.h>

/* the imaginary tomjnet.h of the slide */
typedef struct { char name[64]; } Topic;           /* C has no std::string: a fixed char buffer */
static int episodes = 0;
static int alive(void) { return episodes < 3; }     /* three episodes, then the demo ends */
static Topic next_lab_topic(void) {
    static const char *topics[] = {"L1, L2 and L3: the cache hierarchy", "Cache lines and locality",
                                   "Cache coherence and MESI"};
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

/* C has no std::queue: a fixed array with a head and a tail index */
#define LAB_CAP 8
typedef struct { Topic items[LAB_CAP]; int head; int tail; } TopicQueue;
static void push(TopicQueue *q, Topic t) { if (q->tail < LAB_CAP) q->items[q->tail++] = t; }
static int empty(const TopicQueue *q) { return q->head == q->tail; }

int main(void) {
    TopicQueue lab = { .head = 0, .tail = 0 };
    while (alive()) {
        push(&lab, next_lab_topic());      /* next: L1, L2 and L3 */
        push(&lab, viewer_request());      /* the comments are the backlog */
        subscribe();                       /* always a cache hit */
    }

    printf("the backlog of the Cache and NUMA Lab, in order:\n");
    while (!empty(&lab)) {
        printf("  %s\n", lab.items[lab.head].name);
        ++lab.head;                        /* pop */
    }
    return 0;
}
