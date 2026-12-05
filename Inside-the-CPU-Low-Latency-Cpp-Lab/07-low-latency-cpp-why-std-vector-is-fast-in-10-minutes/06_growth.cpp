// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 6: push_back: amortized o(1)
// Build: make 06_growth
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    std::cout << "size -> new capacity\n";

    std::vector<int> v;
    std::size_t cap = v.capacity();          // 0: no heap block yet
    for (int i = 0; i < 1000; ++i) {
        v.push_back(i);                      // O(1) amortized
        if (v.capacity() != cap) {           // it was full: allocate,
            cap = v.capacity();              // move every element, free
            std::cout << v.size() << " -> " << cap << "\n";
        }
    }

    // count the reallocations and the elements they moved, for a larger run
    const std::size_t n = 1000000;
    std::vector<int> w;
    std::size_t reallocations = 0, moved = 0, last = w.capacity();
    double first_factor = 0.0, last_factor = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        std::size_t size_before = w.size();
        w.push_back(static_cast<int>(i));
        if (w.capacity() != last) {
            ++reallocations;
            moved += size_before;            // every element that existed was moved to the new block
            if (last >= 16) {
                last_factor = static_cast<double>(w.capacity()) / static_cast<double>(last);
                if (first_factor == 0.0) first_factor = last_factor;
            }
            last = w.capacity();
        }
    }
    std::cout << "\n" << n << " pushes: " << reallocations << " reallocations, " << moved << " element moves in total\n";
    std::cout << "moves per push: " << static_cast<double>(moved) / static_cast<double>(n)
              << " (a constant: that is what amortized O(1) means)\n";
    std::cout << "growth factor of this standard library: about " << last_factor
              << " (2 in libstdc++ and libc++, 1.5 in MSVC)\n";
    std::cout << "final size " << w.size() << ", capacity " << w.capacity() << "\n";
    return (v.size() == 1000 && w.size() == n && first_factor > 1.0) ? 0 : 1;
}
