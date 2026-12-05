/* clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 11: thank you (C version of 11_while_alive.cpp) */
/* Build: make 11_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* the imaginary tomjnet.h of the slide */
typedef struct { char name[64]; } Topic;

/* C has no std::vector: a fixed array with a count */
enum { BATCH_CAP = 16 };
typedef struct { Topic items[BATCH_CAP]; size_t count; } TopicBatch;

static void push_back(TopicBatch *b, Topic t) { if (b->count < BATCH_CAP) b->items[b->count++] = t; }

static int episodes = 0;
static bool alive(void) { return episodes < 3; }                 /* three episodes, then the demo ends */
static Topic next_cpp_topic(void) {
    static const char *topics[] = {"interrupts against busy polling",
                                   "jitter and tail latency: a measurement lab",
                                   "the PCIe and DMA Lab"};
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
    TopicBatch batch = {0};                  /* one clock read pair */
    while (alive()) {
        push_back(&batch, next_cpp_topic()); /* busy polling is next */
        push_back(&batch, viewer_request()); /* cost divided by n */
        subscribe();                         /* lifetime benefit */
    }

    printf("topics in the batch:\n");
    for (size_t i = 0; i < batch.count; ++i) printf("  %s\n", batch.items[i].name);
    return 0;
}
