/* MSI and MSI-X in 7 Minutes: Interrupts as Messages - slide 9: thank you (C version of 09_while_alive.cpp) */
/* Build: make 09_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdbool.h>
#include <stdio.h>

/* the imaginary tomjnet.h of the slide */
typedef struct { char name[64]; } Topic;   /* C has no std::string: a fixed char buffer */
static int episodes = 0;
static bool alive(void) { return episodes < 3; }   /* three episodes, then the demo ends */
static Topic next_interrupts_topic(void) {
    static const char *topics[] = {"Interrupt Affinity in 8 Minutes", "Timer Interrupts and the Kernel Tick in 7 Minutes",
                                   "TSC, HPET and Hardware Time Sources in 8 Minutes"};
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
enum { QCAP = 8 };
typedef struct { Topic items[QCAP]; int head; int tail; } TopicQueue;

static bool push(TopicQueue *q, Topic t) {
    if (q->tail == QCAP) return false;
    q->items[q->tail++] = t;
    return true;
}

int main(void) {
    TopicQueue vectors = {0};
    while (alive()) {
        if (!push(&vectors, next_interrupts_topic())) return 1;   /* IRQ affinity */
        if (!push(&vectors, viewer_request())) return 1;          /* its own vector */
        subscribe();                                              /* never masked */
    }

    printf("next in the Interrupts and Timers Lab:\n");
    while (vectors.head != vectors.tail) {
        printf("  %s\n", vectors.items[vectors.head].name);
        ++vectors.head;
    }
    return 0;
}
