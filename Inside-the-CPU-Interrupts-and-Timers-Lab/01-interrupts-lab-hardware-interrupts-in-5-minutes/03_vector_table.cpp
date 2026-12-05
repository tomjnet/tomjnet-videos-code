// Hardware Interrupts in 5 Minutes: From Device to Handler - slide 3: the vector table, as a model
// Build: make 03_vector_table
// A portable model of the x86 interrupt descriptor table: 256 entries, each one the address of a handler.
// The real IDT holds gate descriptors and only the kernel can load it; this is as close as user code gets.
#include <array>
#include <cstddef>
#include <iostream>

struct Frame { std::size_t return_address; unsigned flags; };   // what the CPU pushes before the jump

static std::size_t program_counter = 1000;                      // the interrupted program, as a number
static int spurious_count = 0;

static Frame save_state() {
    std::cout << "  cpu: instruction finished, saving return address " << program_counter << " and flags\n";
    return Frame{program_counter, 0x202u};
}
static void restore_state(const Frame& f) {
    program_counter = f.return_address;
    std::cout << "  cpu: iret, flags 0x" << std::hex << f.flags << std::dec
              << ", resuming at " << program_counter << "\n";
}
static void spurious(std::size_t vector) {
    ++spurious_count;
    std::cout << "  kernel: spurious interrupt on vector " << vector << ", counted and ignored\n";
}
static void keyboard_handler() { std::cout << "  handler: keyboard top half, read the scan code, return\n"; }
static void nic_handler() { std::cout << "  handler: NIC top half, acknowledge, queue the packet work, return\n"; }

using Handler = void (*)();             // one entry: a code address
std::array<Handler, 256> idt{};         // x86: vectors 0 to 255

void deliver(std::size_t vector) {      // what the CPU does, as C++
    Frame saved = save_state();         // return address and flags
    if (idt[vector]) idt[vector]();     // O(1): index, then jump
    else spurious(vector);              // nobody registered
    restore_state(saved);               // iret: resume the program
}

int main() {
    idt[33] = keyboard_handler;             // 0 to 31 belong to CPU faults
    idt[43] = nic_handler;                  // 32 to 255: devices, timers
    std::cout << "vector 43, the NIC raised its line:\n";
    deliver(43);                            // the NIC raised its line

    std::cout << "vector 33, a key was pressed:\n";
    deliver(33);
    std::cout << "vector 99, nobody registered a handler:\n";
    deliver(99);

    std::size_t registered = 0;
    for (Handler h : idt) {
        if (h) ++registered;
    }
    std::cout << "table: " << idt.size() << " vectors, " << registered << " handlers, " << spurious_count
              << " spurious; dispatch is one index and one indirect call, O(1)\n";
    return (registered == 2 && spurious_count == 1 && program_counter == 1000) ? 0 : 1;
}
