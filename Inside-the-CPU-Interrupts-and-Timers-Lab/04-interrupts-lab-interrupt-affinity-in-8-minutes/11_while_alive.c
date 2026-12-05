/* Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ - slide 11: thank you (C version of 11_while_alive.cpp) */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif
/* Build: make 11_while_alive_c */
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* #include "tomjnet.h"     the imaginary header of the slide: these few lines stand in for it */
typedef struct { char name[96]; } Topic;
static int episodes = 0;
static bool alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static Topic next_lab_topic(void) {
    static const char *topics[] = {"Timer Interrupts and the Kernel Tick in 7 Minutes",
                                   "TSC, HPET and Hardware Time Sources in 8 Minutes",
                                   "clock_gettime in 8 Minutes: Measuring Short Events Correctly"};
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
    Topic todo[6];                          /* no std::vector in C: a fixed array plus a count */
    size_t count = 0;
    while (alive()) {
        todo[count++] = next_lab_topic();   /* next: the kernel tick */
        todo[count++] = viewer_request();   /* no IRQ needed */
        subscribe();                        /* lifetime benefit */
    }

    printf("todo list of the Interrupts and Timers Lab:\n");
    for (size_t i = 0; i < count; ++i) printf("  %s\n", todo[i].name);
    return 0;
}
