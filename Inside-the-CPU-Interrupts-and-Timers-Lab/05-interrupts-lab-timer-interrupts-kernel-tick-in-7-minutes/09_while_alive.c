/* Timer Interrupts and the Kernel Tick in 7 Minutes - slide 9: thank you (C version of 09_while_alive.cpp) */
/* Build: make 09_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* The imaginary "tomjnet.h" of the slide. */
typedef struct { char name[64]; } Topic;

/* C has no std::queue: a fixed array with a head and a tail index */
enum { QUEUE_CAP = 16 };
typedef struct { Topic items[QUEUE_CAP]; size_t head, tail; } TopicQueue;

static void push(TopicQueue *q, Topic t) { if (q->tail < QUEUE_CAP) q->items[q->tail++] = t; }
static bool empty(const TopicQueue *q) { return q->head == q->tail; }

static int episodes = 0;
static bool alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static Topic next_timer_topic(void) {
    static const char *topics[] = {"TSC, HPET and hardware time sources",
                                   "clock_gettime: measuring short events",
                                   "interrupts vs busy polling"};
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
    TopicQueue todo = {0};
    while (alive()) {
        push(&todo, next_timer_topic());   /* next: TSC, HPET, clocksource */
        push(&todo, viewer_request());     /* no tick needed to wake us */
        subscribe();                       /* one shot, lasts forever */
    }

    printf("queued topics, oldest first:\n");
    while (!empty(&todo)) {
        printf("  %s\n", todo.items[todo.head].name);
        ++todo.head;
    }
    return 0;
}
