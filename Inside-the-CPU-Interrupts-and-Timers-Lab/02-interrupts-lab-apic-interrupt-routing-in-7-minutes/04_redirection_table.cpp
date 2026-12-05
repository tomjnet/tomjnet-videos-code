// APIC and Interrupt Routing in 7 Minutes - slide 4: i/o apic: the redirection table
// Build: make 04_redirection_table
// A portable model of the I/O APIC redirection table. The real entry is 64 bits wide; the model keeps the
// three fields that route. User space never touches the real table, only the kernel does.
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>

// I/O APIC: one redirection entry per input pin, 24 pins is typical
struct Redirection {
    unsigned char vector = 0;   // 32 to 255: what the CPU will see
    unsigned char dest = 0;     // APIC ID of the CPU that takes it
    bool masked = true;         // a masked pin delivers nothing
};

// The same three fields packed the way the hardware lays them out: vector in bits 7-0, mask in bit 16,
// destination in bits 63-56.
static std::uint64_t pack(const Redirection& r) {
    return static_cast<std::uint64_t>(r.vector)
         | (static_cast<std::uint64_t>(r.masked ? 1 : 0) << 16)
         | (static_cast<std::uint64_t>(r.dest) << 56);
}

int main() {
    std::array<Redirection, 24> table{};
    table[1]  = {33, 0, false};     // keyboard: vector 33 to CPU 0
    table[14] = {46, 2, false};     // disk: vector 46 to CPU 2

    table[8]  = {40, 3, false};     // clock (rtc): vector 40 to CPU 3, as in the routing figure
    table[17] = {49, 1, false};     // network card: vector 49 to CPU 1

    std::size_t open_pins = 0;
    std::cout << "pin  vector  dest  masked  64 bit entry\n";
    for (std::size_t pin = 0; pin < table.size(); ++pin) {
        const Redirection& r = table[pin];
        if (r.masked) continue;
        ++open_pins;
        std::cout << (pin < 10 ? "  " : " ") << pin << "  " << int(r.vector) << "      " << int(r.dest)
                  << "     no      0x" << std::hex << pack(r) << std::dec << "\n";
    }
    std::cout << open_pins << " pins routed, " << table.size() - open_pins
              << " still masked (every pin starts masked, as after reset)\n";
    std::cout << "a masked entry packs to 0x" << std::hex << pack(table[0]) << std::dec
              << ": only bit 16 is set\n";
    std::cout << "sizeof(Redirection) in the model: " << sizeof(Redirection)
              << " bytes, the hardware entry: 8 bytes\n";
    return 0;
}
