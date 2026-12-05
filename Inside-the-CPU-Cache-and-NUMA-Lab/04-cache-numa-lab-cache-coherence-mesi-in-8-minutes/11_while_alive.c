/* Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 11: thank you (C version of 11_while_alive.cpp) */
/* Build: make 11_while_alive_c */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdbool.h>
#include <stdio.h>

/* the imaginary tomjnet.h of the slide; C has no std::string, so the line keeps a fixed char buffer */
typedef enum { M, E, S, I } St;
typedef struct { St state; char data[96]; int readers; } Line;
typedef struct { const char *name; } Topic;
static int episodes = 0;
static bool alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static Topic next_cache_topic(void) {
    static const char *topics[] = {"False Sharing: When Independent Threads Collide",
                                   "TLBs, Page Walks and Huge Pages",
                                   "NUMA Topology and Memory Placement"};
    Topic t = { topics[episodes++] };
    return t;
}
static void share(Line *l, const Topic *t) {                 /* many readers, no writer: the line stays Shared */
    l->state = S;
    snprintf(l->data, sizeof l->data, "%s", t->name);
    ++l->readers;
    printf("next in the Cache and NUMA Lab: %s (Shared, readers %d)\n", l->data, l->readers);
}
static void subscribe(void) { printf("  subscribed to TomJNet\n"); }

int main(void) {
    Line channel = { I, "", 0 };        /* starts Invalid */
    while (alive()) {
        Topic next = next_cache_topic();    /* false sharing is next */
        share(&channel, &next);         /* Shared: every viewer reads it */
        subscribe();                    /* Exclusive offer, never stale */
    }
    return channel.state == S ? 0 : 1;
}
