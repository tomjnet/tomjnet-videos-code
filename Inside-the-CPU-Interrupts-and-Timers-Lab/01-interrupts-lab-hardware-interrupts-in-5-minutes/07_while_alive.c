/* Hardware Interrupts in 5 Minutes: From Device to Handler - slide 7: thank you (C version of 07_while_alive.cpp) */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif
/* Build: make 07_while_alive_c
 * The imaginary tomjnet.h, written out: the channel as a vector table that delivers the next episodes. */
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* ---- what "tomjnet.h" would hold ---- */
#define IDT_SIZE 256
typedef void (*Handler)(void);
static int episodes = 0;
static bool alive(void) { return episodes < 3; }             /* three episodes, then the demo ends */
static void next_interrupt_topic(void) {
    static const char *topics[] = {"APIC and Interrupt Routing in 7 Minutes",
                                   "MSI and MSI-X in 7 Minutes: Interrupts as Messages",
                                   "Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ"};
    printf("vector 32: next topic: %s\n", topics[episodes]);
}
static void viewer_request(void) { printf("vector 33: viewer request #%d\n", episodes); }
static size_t pending_vector(void) { return episodes == 1 ? 33u : 32u; }
static void deliver(Handler const *idt, size_t vector) {     /* pointer to the first of IDT_SIZE entries */
    if (idt[vector]) idt[vector]();
}
static void subscribe(void) {
    printf("  subscribed to TomJNet\n");
    ++episodes;
}
/* ---- end of tomjnet.h ---- */

int main(void) {
    Handler idt[IDT_SIZE] = {0};        /* the channel's vector table */
    idt[32] = next_interrupt_topic;     /* APIC routing is next */
    idt[33] = viewer_request;           /* your comment raises an IRQ */
    while (alive()) {
        deliver(idt, pending_vector()); /* top half: O(1) */
        subscribe();                    /* deferred work, never lost */
    }
    return 0;
}
