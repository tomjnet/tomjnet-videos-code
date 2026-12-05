// TLBs, Page Walks and Huge Pages in 8 Minutes - slide 4: translation reach: entries times page size
// Build: make 04_reach
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>

// translation reach = TLB entries x page size
constexpr std::uint64_t KiB = 1024, MiB = 1024 * KiB;
constexpr std::uint64_t reach(std::uint64_t entries,
                              std::uint64_t page) {
    return entries * page;
}
static_assert(reach(64, 4 * KiB) == 256 * KiB);   // L1 TLB, 4 KiB
static_assert(reach(64, 2 * MiB) == 128 * MiB);   // same, 2 MiB
static_assert(reach(1536, 4 * KiB) == 6 * MiB);   // L2 TLB, typical

constexpr std::uint64_t GiB = 1024 * MiB;

static std::string human(std::uint64_t bytes) {
    if (bytes >= GiB && bytes % GiB == 0) return std::to_string(bytes / GiB) + " GiB";
    if (bytes >= MiB && bytes % MiB == 0) return std::to_string(bytes / MiB) + " MiB";
    return std::to_string(bytes / KiB) + " KiB";
}

struct Row { const char* tlb; std::uint64_t entries; std::uint64_t page; };

int main() {
    // typical entry counts: yours differ per CPU and per page size (cpuid -1 | grep -i tlb lists them)
    const Row rows[] = {
        {"first level TLB ", 64, 4 * KiB},
        {"second level TLB", 1536, 4 * KiB},
        {"first level TLB ", 64, 2 * MiB},
        {"second level TLB", 1536, 2 * MiB},
        {"second level TLB", 1536, 1 * GiB},
    };
    const std::uint64_t working_set = 256 * MiB;   // the buffer of slides 6 and 7

    std::cout << "translation reach = entries x page size (typical entry counts)\n\n";
    std::cout << "  TLB                 entries   page      reach      covers 256 MiB?\n";
    for (const Row& r : rows) {
        const std::uint64_t bytes = reach(r.entries, r.page);
        std::cout << "  " << r.tlb << "  " << std::setw(8) << r.entries << "   " << std::setw(7) << human(r.page)
                  << "   " << std::setw(8) << human(bytes) << "   " << (bytes >= working_set ? "yes" : "no: page walks")
                  << "\n";
    }

    std::cout << "\ntranslations the 256 MiB working set needs:\n";
    std::cout << "  4 KiB pages: " << working_set / (4 * KiB) << "\n";
    std::cout << "  2 MiB pages: " << working_set / (2 * MiB) << "\n";
    std::cout << "  ratio      : " << (2 * MiB) / (4 * KiB) << " times fewer with huge pages\n";
    return 0;
}
