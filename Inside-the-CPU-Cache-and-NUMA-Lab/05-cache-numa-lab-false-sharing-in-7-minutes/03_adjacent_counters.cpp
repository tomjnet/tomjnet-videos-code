// False Sharing in 7 Minutes: When Independent Threads Collide - slide 3: adjacent counters in one struct
// Build: make 03_adjacent_counters
#include <atomic>
#include <cstdint>
#include <iostream>

// Two independent counters, declared next to each other.
struct Counters {
    std::atomic<std::uint64_t> a{0};   // only thread 1 writes a
    std::atomic<std::uint64_t> b{0};   // only thread 2 writes b
};

int main() {
    Counters c;
    auto pa = reinterpret_cast<std::uintptr_t>(&c.a);
    auto pb = reinterpret_cast<std::uintptr_t>(&c.b);
    std::cout << "sizeof(Counters) = " << sizeof(Counters) << "\n";  // 16
    std::cout << "distance a to b  = " << pb - pa << " bytes\n";      // 8
    std::cout << "same 64 B line   = " << (pa / 64 == pb / 64) << "\n";

    // The same test on the numbers behind it: line number and offset inside the line.
    std::cout << "\n";
    std::cout << "a: line " << pa / 64 << ", offset " << pa % 64 << "\n";
    std::cout << "b: line " << pb / 64 << ", offset " << pb % 64 << "\n";
    if (pa / 64 == pb / 64)
        std::cout << "one cache line holds both counters: a write to a invalidates b on the other core\n";
    else
        std::cout << "this run placed the struct across a line boundary (offset 56): rare, run it again\n";

    // Neighbours do not need a struct: two small globals or two small heap blocks are often neighbours too.
    static std::atomic<std::uint64_t> g1{0};
    static std::atomic<std::uint64_t> g2{0};
    auto p1 = reinterpret_cast<std::uintptr_t>(&g1);
    auto p2 = reinterpret_cast<std::uintptr_t>(&g2);
    std::cout << "\ntwo separate statics: distance " << (p1 > p2 ? p1 - p2 : p2 - p1) << " bytes, same line = "
              << (p1 / 64 == p2 / 64) << "\n";
    return 0;
}
