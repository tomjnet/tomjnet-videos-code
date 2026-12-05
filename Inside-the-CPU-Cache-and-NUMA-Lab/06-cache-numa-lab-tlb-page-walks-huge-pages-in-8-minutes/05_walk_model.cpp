// TLBs, Page Walks and Huge Pages in 8 Minutes - slide 5: a page walk in portable c++
// Build: make 05_walk_model
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>

// x86-64, 4 KiB pages: 48 bit address = 9 + 9 + 9 + 9 + 12 bits
struct Walk { unsigned l4, l3, l2, l1, offset; };

constexpr Walk split(std::uint64_t va) {
    return { unsigned(va >> 39) & 511,   // level 4: 1 memory read
             unsigned(va >> 30) & 511,   // level 3: 1 memory read
             unsigned(va >> 21) & 511,   // level 2: 2 MiB page ends
             unsigned(va >> 12) & 511,   // level 1: 4 KiB page ends
             unsigned(va) & 4095 };      // offset: never translated
}
// TLB miss: up to 4 memory reads before the data; TLB hit: 0

// the inverse, to check the model: glue the five fields back together
constexpr std::uint64_t join(const Walk& w) {
    return (std::uint64_t{w.l4} << 39) | (std::uint64_t{w.l3} << 30) | (std::uint64_t{w.l2} << 21)
         | (std::uint64_t{w.l1} << 12) | std::uint64_t{w.offset};
}

static void show(const char* what, std::uint64_t va) {
    const Walk w = split(va);
    std::cout << "  " << std::left << std::setw(22) << what << std::right << " 0x" << std::hex << std::setfill('0')
              << std::setw(12) << va << std::dec << std::setfill(' ') << "   l4 " << std::setw(3) << w.l4 << "  l3 "
              << std::setw(3) << w.l3 << "  l2 " << std::setw(3) << w.l2 << "  l1 " << std::setw(3) << w.l1
              << "  offset " << std::setw(4) << w.offset << "\n";
}

static int g_global = 7;

int main() {
    // a fixed address first, so every machine prints the same five lines
    const std::uint64_t base = 0x00007f3a12345678ull;
    std::cout << "model addresses: which index changes with the distance\n";
    show("base", base);
    show("base + 4 KiB", base + (1ull << 12));     // next page: l1 changes
    show("base + 2 MiB", base + (1ull << 21));     // next level 1 table: l2 changes
    show("base + 1 GiB", base + (1ull << 30));     // next level 2 table: l3 changes
    show("base + 512 GiB", base + (1ull << 39));   // next level 3 table: l4 changes

    // the same address seen through a 2 MiB page: the walk ends at level 2, the offset is 21 bits
    const Walk w = split(base);
    const std::uint64_t huge_offset = base & ((1ull << 21) - 1);
    std::cout << "\nas a 2 MiB page: l4 " << w.l4 << "  l3 " << w.l3 << "  l2 " << w.l2 << "  offset " << huge_offset
              << " (21 bits): 3 reads instead of 4, one TLB entry instead of 512\n";

    // live addresses of this process: neighbours share the upper indexes
    int on_stack = 1;
    auto on_heap = std::make_unique<int>(2);
    std::cout << "\nlive addresses of this run (they change from run to run)\n";
    show("stack variable", reinterpret_cast<std::uintptr_t>(&on_stack));
    show("heap object", reinterpret_cast<std::uintptr_t>(on_heap.get()));
    show("global variable", reinterpret_cast<std::uintptr_t>(&g_global));
    std::cout << "  values: " << on_stack << " " << *on_heap << " " << g_global << "\n";

    // correctness: the five fields hold every one of the 48 bits
    const std::uint64_t checks[] = {base, base + (1ull << 21), 0x0000000000401000ull, 0x00007fffffffffffull};
    for (std::uint64_t va : checks) {
        if (join(split(va)) != va) {
            std::cout << "FAIL: split and join disagree\n";
            return 1;
        }
    }
    std::cout << "\nsplit then join gives back every address: the model holds all 48 bits\n";
    return 0;
}
