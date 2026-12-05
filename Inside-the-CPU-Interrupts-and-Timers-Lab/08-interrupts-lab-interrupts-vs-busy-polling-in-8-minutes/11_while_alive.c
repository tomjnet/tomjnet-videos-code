/* Interrupts vs Busy Polling in 8 Minutes - slide 11: thank you (C version of 11_while_alive.cpp) */
/* Build: make 11_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE                  /* sched_setaffinity, CPU_SET, O_DIRECT, clock_gettime */
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS      /* fopen, strerror: MSVC deprecates the standard names */
#endif

#include <stdbool.h>
#include <stdio.h>

/* the imaginary tomjnet.h of the slide; C has no std::string, so a Topic owns a fixed char buffer */
typedef struct { char name[80]; } Topic;
static int episodes = 0;
static bool alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static Topic next_lab_topic(void) {
    static const char *topics[] = {"Jitter and Tail Latency: A Measurement Lab in 10 Minutes",
                                   "PCIe and DMA Lab: how devices reach memory",
                                   "GPU and Accelerator Lab: when to leave the CPU"};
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

/* C has no std::queue: a fixed ring buffer with a head and a count does the same first in first out job */
#define QUEUE_CAP 8
typedef struct { Topic items[QUEUE_CAP]; int head; int count; } TopicQueue;
static bool q_push(TopicQueue *q, Topic t) {
    if (q->count == QUEUE_CAP) return false;
    q->items[(q->head + q->count) % QUEUE_CAP] = t;
    ++q->count;
    return true;
}
static const Topic *q_front(const TopicQueue *q) { return &q->items[q->head]; }
static void q_pop(TopicQueue *q) { q->head = (q->head + 1) % QUEUE_CAP; --q->count; }

int main(void) {
    static TopicQueue todo;
    bool ok = true;
    while (alive()) {
        ok = q_push(&todo, next_lab_topic()) && ok;   /* jitter and tail latency */
        ok = q_push(&todo, viewer_request()) && ok;   /* never polled, always heard */
        subscribe();                                  /* lifetime benefit */
    }

    printf("queued topics, first in first out:\n");
    while (todo.count > 0) {
        printf("  %s\n", q_front(&todo)->name);
        q_pop(&todo);
    }
    return ok ? 0 : 1;
}
