// Low Latency C++ in 5 Minutes: What It Is and Why It Matters - slide 5: why c++, and why the hardware matters
// Build: make 05_same_big_o
#include <chrono>
#include <cstddef>
#include <iostream>
#include <list>
#include <vector>

template <class F>
static double ms(F&& f) {
    auto t0 = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main() {
    const std::size_t n = 2000000;

    std::vector<int> v(n, 1);              // one contiguous block
    std::list<int>   l(n, 1);              // one node per element

    long long a = 0, b = 0;
    double tv = ms([&] {
        for (int x : v) a += x;            // O(n): the next value is
    });                                    // already in the cache
    double tl = ms([&] {
        for (int x : l) b += x;            // O(n): every node can be
    });                                    // a cache miss
    // same Big-O, same result, often several times slower

    std::cout << "elements:     " << n << "\n";
    std::cout << "vector sum:   " << a << " in " << tv << " ms (this machine)\n";
    std::cout << "list sum:     " << b << " in " << tl << " ms (this machine)\n";
    if (tv > 0.0) std::cout << "list / vector: " << tl / tv << " times\n";
    std::cout << "a fresh list is still laid out almost in order; a list that lived through\n"
                 "inserts and erases scatters its nodes and the gap grows (episode 5)\n";
    return a == b ? 0 : 1;                 // same result is the only thing we assert
}
