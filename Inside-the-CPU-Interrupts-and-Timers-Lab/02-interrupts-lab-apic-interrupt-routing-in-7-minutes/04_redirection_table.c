/* APIC and Interrupt Routing in 7 Minutes - slide 4: i/o apic: the redirection table (C version of 04_redirection_table.cpp) */
/* Build: make 04_redirection_table_c */
/* A portable model of the I/O APIC redirection table. The real entry is 64 bits wide; the model keeps the */
/* three fields that route. User space never touches the real table, only the kernel does. */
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

/* I/O APIC: one redirection entry per input pin, 24 pins is typical */
typedef struct {
    unsigned char vector;   /* 32 to 255: what the CPU will see */
    unsigned char dest;     /* APIC ID of the CPU that takes it */
    bool masked;            /* a masked pin delivers nothing */
} Redirection;

/* The same three fields packed the way the hardware lays them out: vector in bits 7-0, mask in bit 16, */
/* destination in bits 63-56. */
static uint64_t pack(const Redirection *r) {
    return (uint64_t)r->vector
         | ((uint64_t)(r->masked ? 1 : 0) << 16)
         | ((uint64_t)r->dest << 56);
}

int main(void) {
    enum { NPINS = 24 };
    Redirection table[NPINS];
    /* C has no default member initialisers: every pin starts masked by hand */
    for (size_t pin = 0; pin < NPINS; ++pin) {
        table[pin].vector = 0;
        table[pin].dest = 0;
        table[pin].masked = true;
    }
    table[1]  = (Redirection){33, 0, false};   /* keyboard: vector 33 to CPU 0 */
    table[14] = (Redirection){46, 2, false};   /* disk: vector 46 to CPU 2 */

    table[8]  = (Redirection){40, 3, false};   /* clock (rtc): vector 40 to CPU 3, as in the routing figure */
    table[17] = (Redirection){49, 1, false};   /* network card: vector 49 to CPU 1 */

    size_t open_pins = 0;
    printf("pin  vector  dest  masked  64 bit entry\n");
    for (size_t pin = 0; pin < NPINS; ++pin) {
        const Redirection *r = &table[pin];
        if (r->masked) continue;
        ++open_pins;
        printf("%s%zu  %d      %d     no      0x%" PRIx64 "\n",
               pin < 10 ? "  " : " ", pin, (int)r->vector, (int)r->dest, pack(r));
    }
    printf("%zu pins routed, %zu still masked (every pin starts masked, as after reset)\n",
           open_pins, (size_t)NPINS - open_pins);
    printf("a masked entry packs to 0x%" PRIx64 ": only bit 16 is set\n", pack(&table[0]));
    printf("sizeof(Redirection) in the model: %zu bytes, the hardware entry: 8 bytes\n",
           sizeof(Redirection));
    return 0;
}
