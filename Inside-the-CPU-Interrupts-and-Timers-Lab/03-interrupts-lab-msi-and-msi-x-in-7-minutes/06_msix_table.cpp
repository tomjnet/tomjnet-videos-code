// MSI and MSI-X in 7 Minutes: Interrupts as Messages - slide 6: a model of the msi-x table
// Build: make 06_msix_table
//
// A portable model: eight MSI-X entries fire at eight modeled CPUs. One entry is masked while its queue is
// busy, the way a polling network driver does it: the vector is held in the pending bit, then sent on unmask.
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>

static std::array<int, 8> g_received{};       // interrupts taken per modeled CPU

static void deliver(std::uint64_t address, std::uint32_t data) {
    std::size_t cpu = static_cast<std::size_t>((address >> 12) & 0xFF);
    ++g_received[cpu % g_received.size()];
    std::cout << "    write 0x" << std::hex << std::uppercase << data << " to 0x" << address << std::dec
              << "  -> CPU " << cpu << " runs vector " << (data & 0xFF) << "\n";
}

struct MsixEntry {                 // 16 bytes in a BAR of the device
    std::uint64_t address;         // where to write: picks the CPU
    std::uint32_t data;            // what to write: the vector
    bool masked, pending;          // vector control, pending bit
};
void fire(MsixEntry& e) {          // the device wants attention
    if (e.masked) { e.pending = true; return; }   // held, not lost
    deliver(e.address, e.data);    // 1 memory write, 0 pins
}
void unmask(MsixEntry& e) {        // driver ready: late, not lost
    e.masked = false; if (e.pending) { e.pending = false; fire(e); }
}

int main() {
    std::array<MsixEntry, 8> table{};
    for (std::uint32_t q = 0; q < 8; ++q) {
        table[q] = MsixEntry{0xFEE00000ull | (std::uint64_t{q} << 12), 0x41 + q, false, false};
    }

    std::cout << "1. every queue fires once, nothing masked:\n";
    for (auto& e : table) fire(e);

    std::cout << "2. the driver masks entry 5 and drains queue 5 by polling; the device fires it 3 times:\n";
    table[5].masked = true;
    for (int i = 0; i < 3; ++i) fire(table[5]);
    std::cout << "    no write left the device; pending bit of entry 5 = " << table[5].pending << "\n";

    std::cout << "3. the other queues are not affected by that mask:\n";
    fire(table[2]);

    std::cout << "4. the driver unmasks entry 5: one delivery for the three requests (a bit, not a counter):\n";
    unmask(table[5]);

    std::cout << "interrupts taken per modeled CPU:";
    for (int n : g_received) std::cout << " " << n;
    std::cout << "\n";

    const std::array<int, 8> expected{1, 1, 2, 1, 1, 2, 1, 1};
    bool ok = g_received == expected && !table[5].pending && !table[5].masked;
    std::cout << (ok ? "model check: OK\n" : "model check: FAILED\n");
    return ok ? 0 : 1;
}
