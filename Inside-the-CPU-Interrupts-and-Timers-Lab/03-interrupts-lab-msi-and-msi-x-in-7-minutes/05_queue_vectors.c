/* MSI and MSI-X in 7 Minutes: Interrupts as Messages - slide 5: one vector per queue per core (C version of 05_queue_vectors.cpp) */
/* Build: make 05_queue_vectors_c */
/* */
/* A portable model of what a multiqueue NIC driver does at start: one MSI-X entry per queue, each entry */
/* aimed at its own CPU. Then packets arrive on the queues and we count which modeled CPU was interrupted, */
/* the same diagonal a healthy NIC draws in /proc/interrupts. */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint64_t address;
    uint32_t data;
    bool masked;
} MsixEntry;

static uint64_t msi_address(uint32_t cpu) { return 0xFEE00000ull | ((uint64_t)cpu << 12); }

/* C has no std::mt19937: a fixed-seed splitmix64, so the per queue counts differ from the C++ run */
static uint64_t splitmix64(uint64_t *state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

enum { QUEUES = 8, CPUS = 8 };

int main(void) {
    const uint32_t first_vector = 0x41;
    MsixEntry table[QUEUES] = {{0}};

    /* one MSI-X vector per queue, one queue per core: nothing shared */
    for (uint32_t q = 0; q < QUEUES; ++q) {
        table[q].address = msi_address(q % CPUS);  /* queue q to CPU q */
        table[q].data = first_vector + q;          /* its own vector */
        table[q].masked = false;
    }
    /* a packet on queue 2 interrupts CPU 2 only: its cache is warm */
    /* and no other core wakes up (0 cross core wakeups) */

    printf("MSI-X table after the driver programmed it:\n");
    for (uint32_t q = 0; q < QUEUES; ++q) {
        printf("  entry %" PRIu32 ": address 0x%" PRIX64 "  data 0x%" PRIX32 "  masked %s\n", q, table[q].address,
               table[q].data, table[q].masked ? "yes" : "no");
    }

    /* 10000 packets, each flow hashed to one queue (fixed seed: every run and every toolchain does the same work). */
    uint64_t rng = 42;
    long counts[QUEUES][CPUS] = {{0}};
    long cross_core = 0;
    for (int p = 0; p < 10000; ++p) {
        uint32_t q = (uint32_t)(splitmix64(&rng) % QUEUES);
        uint32_t cpu = (uint32_t)((table[q].address >> 12) & 0xFF);
        ++counts[q][cpu];
        if (cpu != q) ++cross_core;
    }

    printf("\ninterrupts per queue and modeled CPU (compare with /proc/interrupts on a real NIC):\n        ");
    for (uint32_t c = 0; c < CPUS; ++c) {
        char label[16];
        snprintf(label, sizeof label, "CPU%" PRIu32, c);
        printf("%6s", label);
    }
    printf("\n");
    for (uint32_t q = 0; q < QUEUES; ++q) {
        printf("  rx-%" PRIu32 "  ", q);
        for (uint32_t c = 0; c < CPUS; ++c) printf("%6ld", counts[q][c]);
        printf("\n");
    }
    printf("cross core interrupts: %ld (a diagonal: every queue counts on its own CPU)\n", cross_core);
    return cross_core == 0 ? 0 : 1;
}
