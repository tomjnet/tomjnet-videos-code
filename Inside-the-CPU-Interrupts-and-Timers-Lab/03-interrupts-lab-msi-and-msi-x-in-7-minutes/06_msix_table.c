/* MSI and MSI-X in 7 Minutes: Interrupts as Messages - slide 6: a model of the msi-x table (C version of 06_msix_table.cpp) */
/* Build: make 06_msix_table_c */
/* */
/* A portable model: eight MSI-X entries fire at eight modeled CPUs. One entry is masked while its queue is */
/* busy, the way a polling network driver does it: the vector is held in the pending bit, then sent on unmask. */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { NCPU = 8 };
static int g_received[NCPU];       /* interrupts taken per modeled CPU */

static void deliver(uint64_t address, uint32_t data) {
    size_t cpu = (size_t)((address >> 12) & 0xFF);
    ++g_received[cpu % NCPU];
    printf("    write 0x%" PRIX32 " to 0x%" PRIX64 "  -> CPU %zu runs vector %" PRIu32 "\n", data, address, cpu,
           data & 0xFF);
}

typedef struct {                   /* 16 bytes in a BAR of the device */
    uint64_t address;              /* where to write: picks the CPU */
    uint32_t data;                 /* what to write: the vector */
    bool masked, pending;          /* vector control, pending bit */
} MsixEntry;

/* C has no references: the entry is passed by pointer */
static void fire(MsixEntry *e) {   /* the device wants attention */
    if (e->masked) { e->pending = true; return; }   /* held, not lost */
    deliver(e->address, e->data);  /* 1 memory write, 0 pins */
}
static void unmask(MsixEntry *e) { /* driver ready: late, not lost */
    e->masked = false; if (e->pending) { e->pending = false; fire(e); }
}

int main(void) {
    MsixEntry table[8];
    for (uint32_t q = 0; q < 8; ++q) {
        MsixEntry e = {0xFEE00000ull | ((uint64_t)q << 12), 0x41 + q, false, false};
        table[q] = e;
    }

    printf("1. every queue fires once, nothing masked:\n");
    for (int q = 0; q < 8; ++q) fire(&table[q]);

    printf("2. the driver masks entry 5 and drains queue 5 by polling; the device fires it 3 times:\n");
    table[5].masked = true;
    for (int i = 0; i < 3; ++i) fire(&table[5]);
    printf("    no write left the device; pending bit of entry 5 = %d\n", table[5].pending ? 1 : 0);

    printf("3. the other queues are not affected by that mask:\n");
    fire(&table[2]);

    printf("4. the driver unmasks entry 5: one delivery for the three requests (a bit, not a counter):\n");
    unmask(&table[5]);

    printf("interrupts taken per modeled CPU:");
    for (int c = 0; c < NCPU; ++c) printf(" %d", g_received[c]);
    printf("\n");

    static const int expected[NCPU] = {1, 1, 2, 1, 1, 2, 1, 1};
    bool ok = memcmp(g_received, expected, sizeof expected) == 0 && !table[5].pending && !table[5].masked;
    printf("%s", ok ? "model check: OK\n" : "model check: FAILED\n");
    return ok ? 0 : 1;
}
