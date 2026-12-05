/* MSI and MSI-X in 7 Minutes: Interrupts as Messages - slide 3: msi: an interrupt is a memory write (C version of 03_msi_message.cpp) */
/* Build: make 03_msi_message_c */
/* */
/* A portable model: it composes the address and data pair of an x86 MSI message and decodes it again. */
/* Nothing here touches a device; the kernel writes the real pair into the MSI capability of the device. */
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

/* MSI: an interrupt is one memory write, no pin, no I/O APIC */
typedef struct {
    uint64_t address;   /* 0xFEE00000 | (APIC id << 12) on x86 */
    uint32_t data;      /* low 8 bits: the vector, 32 to 255 */
} MsiMessage;

static MsiMessage compose(uint32_t apic_id, uint32_t vector) {
    MsiMessage m = {0xFEE00000ull | ((uint64_t)apic_id << 12), vector};
    return m;
}

static void print(const char *what, const MsiMessage *msg) {
    printf("  %s: address 0x%" PRIX64 "  data 0x%" PRIX32 "  -> APIC id %" PRIu64 ", vector %" PRIu32 "\n", what,
           msg->address, msg->data, (msg->address >> 12) & 0xFF, msg->data & 0xFF);
}

int main(void) {
    MsiMessage m = compose(3, 0x41);             /* CPU 3, vector 0x41 */
    uint64_t cpu = (m.address >> 12) & 0xFF;     /* decoded on arrival: 3 */
    uint32_t vec = m.data & 0xFF;                /* cost: 1 PCIe write */

    printf("one MSI message (a model of what the kernel programs into the device):\n");
    print("compose(3, 0x41)", &m);
    printf("  decoded on arrival: APIC id %" PRIu64 ", vector %" PRIu32 "\n\n", cpu, vec);

    /* Plain MSI with 4 vectors: one address, consecutive data values, so one destination for all of them. */
    printf("plain MSI, 4 vectors: the device adds n to the data, the address never changes:\n");
    for (uint32_t n = 0; n < 4; ++n) {
        MsiMessage k = {m.address, m.data + n};
        print("  vector", &k);
    }
    printf("  same address four times: every vector lands on the same CPU\n\n");

    /* MSI-X: one address per vector, so the destination can differ. */
    printf("MSI-X, 4 vectors: each table entry has its own address:\n");
    bool ok = true;
    for (uint32_t n = 0; n < 4; ++n) {
        MsiMessage k = compose(n, 0x41 + n);
        ok = ok && ((k.address >> 12) & 0xFF) == n && (k.data & 0xFF) == 0x41 + n;
        print("  vector", &k);
    }
    printf("%s", ok ? "round trip check: OK\n" : "round trip check: FAILED\n");
    return ok && cpu == 3 && vec == 0x41 ? 0 : 1;
}
