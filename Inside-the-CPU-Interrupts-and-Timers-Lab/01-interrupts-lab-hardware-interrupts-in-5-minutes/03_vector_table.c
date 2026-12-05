/* Hardware Interrupts in 5 Minutes: From Device to Handler - slide 3: the vector table, as a model (C version of 03_vector_table.cpp) */
#if defined(__linux__)
#define _GNU_SOURCE
#endif
#if defined(_MSC_VER)
#define _CRT_SECURE_NO_WARNINGS
#endif
/* Build: make 03_vector_table_c
 * A portable model of the x86 interrupt descriptor table: 256 entries, each one the address of a handler.
 * The real IDT holds gate descriptors and only the kernel can load it; this is as close as user code gets.
 * In C the table is a plain array of function pointers, which is exactly what the CPU indexes. */
#include <stddef.h>
#include <stdio.h>

typedef struct { size_t return_address; unsigned flags; } Frame;   /* what the CPU pushes before the jump */

static size_t program_counter = 1000;                              /* the interrupted program, as a number */
static int spurious_count = 0;

static Frame save_state(void) {
    printf("  cpu: instruction finished, saving return address %zu and flags\n", program_counter);
    Frame f = { program_counter, 0x202u };
    return f;
}
static void restore_state(const Frame *f) {
    program_counter = f->return_address;
    printf("  cpu: iret, flags 0x%x, resuming at %zu\n", f->flags, program_counter);
}
static void spurious(size_t vector) {
    ++spurious_count;
    printf("  kernel: spurious interrupt on vector %zu, counted and ignored\n", vector);
}
static void keyboard_handler(void) { printf("  handler: keyboard top half, read the scan code, return\n"); }
static void nic_handler(void) { printf("  handler: NIC top half, acknowledge, queue the packet work, return\n"); }

#define IDT_SIZE 256
typedef void (*Handler)(void);          /* one entry: a code address */
static Handler idt[IDT_SIZE];           /* x86: vectors 0 to 255, all NULL at start */

static void deliver(size_t vector) {    /* what the CPU does, as C */
    Frame saved = save_state();         /* return address and flags */
    if (idt[vector]) idt[vector]();     /* O(1): index, then jump */
    else spurious(vector);              /* nobody registered */
    restore_state(&saved);              /* iret: resume the program */
}

int main(void) {
    idt[33] = keyboard_handler;             /* 0 to 31 belong to CPU faults */
    idt[43] = nic_handler;                  /* 32 to 255: devices, timers */
    printf("vector 43, the NIC raised its line:\n");
    deliver(43);                            /* the NIC raised its line */

    printf("vector 33, a key was pressed:\n");
    deliver(33);
    printf("vector 99, nobody registered a handler:\n");
    deliver(99);

    size_t registered = 0;
    for (size_t i = 0; i < IDT_SIZE; ++i) {
        if (idt[i]) ++registered;
    }
    printf("table: %d vectors, %zu handlers, %d spurious; dispatch is one index and one indirect call, O(1)\n",
           IDT_SIZE, registered, spurious_count);
    return (registered == 2 && spurious_count == 1 && program_counter == 1000) ? 0 : 1;
}
