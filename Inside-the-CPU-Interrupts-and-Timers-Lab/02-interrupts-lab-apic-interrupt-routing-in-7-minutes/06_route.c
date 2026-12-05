/* APIC and Interrupt Routing in 7 Minutes - slide 6: route a pin to a cpu: the model (C version of 06_route.cpp) */
/* Build: make 06_route_c */
/* The two halves together: the I/O APIC table picks the vector and the CPU, the local APIC of that CPU */
/* checks the priority. A portable model with deterministic output; nothing here touches real hardware. */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef struct {                         /* slide 3 */
    unsigned id;
    int in_service;
    int pending;
} LocalApic;

static bool apic_accept(LocalApic *cpu, int vector) {
    if (vector <= cpu->in_service) { cpu->pending = vector; return false; }
    cpu->in_service = vector;
    return true;
}

static int apic_eoi(LocalApic *cpu) {
    cpu->in_service = cpu->pending;
    cpu->pending = -1;
    return cpu->in_service;
}

typedef struct {                         /* slide 4 */
    unsigned char vector;
    unsigned char dest;
    bool masked;
} Redirection;

enum { NPINS = 24, NCPUS = 4 };
static Redirection table[NPINS];
static LocalApic cpus[NCPUS];

/* A pin goes high: read its entry, send the vector to one CPU */
static void raise_pin(int pin) {
    const Redirection *r = &table[pin];
    if (r->masked) { printf("pin %d masked\n", pin); return; }
    LocalApic *cpu = &cpus[r->dest];     /* destination: an APIC ID */
    bool now = apic_accept(cpu, r->vector);   /* priority check in the CPU */
    printf("pin %d -> vector %d -> CPU %u%s", pin, (int)r->vector, cpu->id,
           now ? ": handler runs\n" : ": pending\n");
}

int main(void) {
    /* C has no default member initialisers: set the idle and masked states by hand */
    for (unsigned i = 0; i < NCPUS; ++i) {
        cpus[i].id = i;
        cpus[i].in_service = -1;
        cpus[i].pending = -1;
    }
    for (size_t pin = 0; pin < NPINS; ++pin) table[pin].masked = true;
    table[1]  = (Redirection){33, 0, false};   /* keyboard */
    table[8]  = (Redirection){40, 3, false};   /* clock (rtc) */
    table[14] = (Redirection){46, 2, false};   /* disk */
    table[17] = (Redirection){49, 1, false};   /* network card */
    table[12] = (Redirection){44, 2, false};   /* mouse: same CPU as the disk, lower vector */

    printf("four sources, four CPUs:\n");
    raise_pin(1);
    raise_pin(8);
    raise_pin(14);
    raise_pin(17);
    raise_pin(5);                        /* nobody asked for pin 5: still masked */

    printf("\nthe disk handler is still running on CPU 2 and the mouse fires:\n");
    raise_pin(12);
    int next = apic_eoi(&cpus[2]);
    printf("CPU 2 sends EOI for vector 46: vector %d is delivered now\n", next);
    apic_eoi(&cpus[2]);

    printf("\nrewrite one entry (what a write to smp_affinity asks the kernel to do):\n");
    apic_eoi(&cpus[0]);                  /* the keyboard handler finished */
    apic_eoi(&cpus[3]);                  /* the clock handler finished too */
    table[1].dest = 3;
    raise_pin(1);
    printf("same pin, same vector, another CPU: routing is a table, not a wire\n");

    int busy = 0;
    for (size_t i = 0; i < NCPUS; ++i) busy += cpus[i].in_service >= 0 ? 1 : 0;
    printf("handlers still in service: %d (CPU 1 and CPU 3 have not sent EOI)\n", busy);
    return busy == 2 ? 0 : 1;            /* a correctness check of the model, not a timing */
}
