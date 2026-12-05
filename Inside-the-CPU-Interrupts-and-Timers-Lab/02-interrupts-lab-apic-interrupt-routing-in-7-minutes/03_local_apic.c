/* APIC and Interrupt Routing in 7 Minutes - slide 3: local apic: one per logical cpu (C version of 03_local_apic.cpp) */
/* Build: make 03_local_apic_c */
/* A portable model of the routing state of a local APIC. It does not touch the real registers: */
/* user space cannot program an APIC, only the kernel does. */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

/* One local APIC per logical CPU: a model, not the real registers */
typedef struct {
    unsigned id;       /* APIC ID: the address of this CPU */
    int in_service;    /* vector being handled, -1 when idle */
    int pending;       /* waits until the handler sends EOI */
} LocalApic;

/* C has no member functions: the methods take a pointer to the APIC */
static bool apic_accept(LocalApic *cpu, int vector) {   /* higher vector wins */
    if (vector <= cpu->in_service) { cpu->pending = vector; return false; }
    cpu->in_service = vector;
    return true;
}

static int apic_eoi(LocalApic *cpu) {
    cpu->in_service = cpu->pending;
    cpu->pending = -1;
    return cpu->in_service;
}

static void show(const LocalApic *cpu) {
    printf("    CPU %u: in_service %d, pending %d\n", cpu->id, cpu->in_service, cpu->pending);
}

int main(void) {
    enum { NCPUS = 4 };
    LocalApic cpus[NCPUS];
    for (unsigned i = 0; i < NCPUS; ++i) {   /* one APIC ID per logical CPU */
        cpus[i].id = i;
        cpus[i].in_service = -1;
        cpus[i].pending = -1;
    }
    printf("4 logical CPUs, 4 local APICs, all idle\n");
    for (size_t i = 0; i < NCPUS; ++i) show(&cpus[i]);

    LocalApic *cpu2 = &cpus[2];
    printf("\nvector 46 (disk) arrives at CPU 2: %s\n",
           apic_accept(cpu2, 46) ? "accepted, handler runs" : "pending");
    show(cpu2);
    printf("vector 33 (keyboard) arrives while 46 is in service: %s\n",
           apic_accept(cpu2, 33) ? "accepted, handler runs" : "pending");
    show(cpu2);

    int next = apic_eoi(cpu2);
    printf("\nEOI: the handler of 46 is done, the next vector in service is %d\n", next);
    show(cpu2);
    next = apic_eoi(cpu2);
    printf("EOI again: in service is %d (idle)\n", next);
    show(cpu2);

    printf("\nthe model compares whole vectors and keeps one pending slot; a real local APIC keeps\n"
           "one bit per vector and compares priority classes, the vector divided by 16:\n");
    static const int vectors[] = {33, 46, 236};
    for (size_t i = 0; i < sizeof vectors / sizeof vectors[0]; ++i) {
        printf("    vector %d -> priority class %d\n", vectors[i], vectors[i] / 16);
    }
    printf("the other CPUs never noticed: every local APIC has its own state\n");
    show(&cpus[0]);
    return 0;
}
