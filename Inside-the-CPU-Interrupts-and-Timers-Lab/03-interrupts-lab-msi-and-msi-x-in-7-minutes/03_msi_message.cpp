// MSI and MSI-X in 7 Minutes: Interrupts as Messages - slide 3: msi: an interrupt is a memory write
// Build: make 03_msi_message
//
// A portable model: it composes the address and data pair of an x86 MSI message and decodes it again.
// Nothing here touches a device; the kernel writes the real pair into the MSI capability of the device.
#include <cstdint>
#include <iostream>

// MSI: an interrupt is one memory write, no pin, no I/O APIC
struct MsiMessage {
    std::uint64_t address;   // 0xFEE00000 | (APIC id << 12) on x86
    std::uint32_t data;      // low 8 bits: the vector, 32 to 255
};
MsiMessage compose(std::uint32_t apic_id, std::uint32_t vector) {
    return {0xFEE00000ull | (std::uint64_t{apic_id} << 12), vector};
}

static void print(const char* what, const MsiMessage& msg) {
    std::cout << "  " << what << ": address 0x" << std::hex << std::uppercase << msg.address << "  data 0x" << msg.data
              << std::dec << "  -> APIC id " << ((msg.address >> 12) & 0xFF) << ", vector " << (msg.data & 0xFF) << "\n";
}

int main() {
    MsiMessage m = compose(3, 0x41);           // CPU 3, vector 0x41
    auto cpu = (m.address >> 12) & 0xFF;       // decoded on arrival: 3
    auto vec = m.data & 0xFF;                  // cost: 1 PCIe write

    std::cout << "one MSI message (a model of what the kernel programs into the device):\n";
    print("compose(3, 0x41)", m);
    std::cout << "  decoded on arrival: APIC id " << cpu << ", vector " << vec << "\n\n";

    // Plain MSI with 4 vectors: one address, consecutive data values, so one destination for all of them.
    std::cout << "plain MSI, 4 vectors: the device adds n to the data, the address never changes:\n";
    for (std::uint32_t n = 0; n < 4; ++n) {
        MsiMessage k{m.address, m.data + n};
        print("  vector", k);
    }
    std::cout << "  same address four times: every vector lands on the same CPU\n\n";

    // MSI-X: one address per vector, so the destination can differ.
    std::cout << "MSI-X, 4 vectors: each table entry has its own address:\n";
    bool ok = true;
    for (std::uint32_t n = 0; n < 4; ++n) {
        MsiMessage k = compose(n, 0x41 + n);
        ok = ok && ((k.address >> 12) & 0xFF) == n && (k.data & 0xFF) == 0x41 + n;
        print("  vector", k);
    }
    std::cout << (ok ? "round trip check: OK\n" : "round trip check: FAILED\n");
    return ok && cpu == 3 && vec == 0x41 ? 0 : 1;
}
