// MSI and MSI-X in 7 Minutes: Interrupts as Messages - slide 5: one vector per queue per core
// Build: make 05_queue_vectors
//
// A portable model of what a multiqueue NIC driver does at start: one MSI-X entry per queue, each entry
// aimed at its own CPU. Then packets arrive on the queues and we count which modeled CPU was interrupted,
// the same diagonal a healthy NIC draws in /proc/interrupts.
#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>

struct MsixEntry {
    std::uint64_t address;
    std::uint32_t data;
    bool masked;
};

static std::uint64_t msi_address(std::uint32_t cpu) { return 0xFEE00000ull | (std::uint64_t{cpu} << 12); }

int main() {
    constexpr std::uint32_t queues = 8;
    constexpr std::uint32_t cpus = 8;
    constexpr std::uint32_t first_vector = 0x41;
    std::array<MsixEntry, queues> table{};

    // one MSI-X vector per queue, one queue per core: nothing shared
    for (std::uint32_t q = 0; q < queues; ++q) {
        table[q].address = msi_address(q % cpus);  // queue q to CPU q
        table[q].data = first_vector + q;          // its own vector
        table[q].masked = false;
    }
    // a packet on queue 2 interrupts CPU 2 only: its cache is warm
    // and no other core wakes up (0 cross core wakeups)

    std::cout << "MSI-X table after the driver programmed it:\n";
    for (std::uint32_t q = 0; q < queues; ++q) {
        std::cout << "  entry " << q << ": address 0x" << std::hex << std::uppercase << table[q].address << "  data 0x"
                  << table[q].data << std::dec << "  masked " << (table[q].masked ? "yes" : "no") << "\n";
    }

    // 10000 packets, each flow hashed to one queue (fixed seed: every run and every toolchain does the same work).
    std::mt19937 rng(42);
    std::array<std::array<long, cpus>, queues> counts{};
    long cross_core = 0;
    for (int p = 0; p < 10000; ++p) {
        std::uint32_t q = static_cast<std::uint32_t>(rng() % queues);
        std::uint32_t cpu = static_cast<std::uint32_t>((table[q].address >> 12) & 0xFF);
        ++counts[q][cpu];
        if (cpu != q) ++cross_core;
    }

    std::cout << "\ninterrupts per queue and modeled CPU (compare with /proc/interrupts on a real NIC):\n        ";
    for (std::uint32_t c = 0; c < cpus; ++c) std::cout << std::setw(6) << ("CPU" + std::to_string(c));
    std::cout << "\n";
    for (std::uint32_t q = 0; q < queues; ++q) {
        std::cout << "  rx-" << q << "  ";
        for (std::uint32_t c = 0; c < cpus; ++c) std::cout << std::setw(6) << counts[q][c];
        std::cout << "\n";
    }
    std::cout << "cross core interrupts: " << cross_core << " (a diagonal: every queue counts on its own CPU)\n";
    return cross_core == 0 ? 0 : 1;
}
