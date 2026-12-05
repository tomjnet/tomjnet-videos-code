// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 9: reallocation invalidates pointers
// Build: make 09_invalidation
// Undefined behaviour is only observed here (addresses as integers), never executed: nothing reads through p
// after the block has moved.
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

int main() {
    std::cout << "*p before the push, then (same address after the push? 1 = yes):\n";

    std::vector<int> v = {10, 20, 30};       // size 3, capacity 3
    int* p = &v[0];                          // pointer into the block
    std::cout << *p << "\n";                 // 10: valid here
    auto before = reinterpret_cast<std::uintptr_t>(v.data());
    v.push_back(40);                         // full: new block, old freed
    auto after = reinterpret_cast<std::uintptr_t>(v.data());
    std::cout << (before == after) << "\n";  // 0: the block moved
    // *p, references and iterators now point into freed memory
    // fix: reserve first, or keep the index 0 instead of p

    std::cout << "size " << v.size() << ", capacity " << v.capacity() << " after the push\n";

    // fix 1: reserve first, so the push has room and nothing moves
    std::vector<int> r = {10, 20, 30};
    r.reserve(8);
    int* q = &r[0];
    auto r_before = reinterpret_cast<std::uintptr_t>(r.data());
    r.push_back(40);
    auto r_after = reinterpret_cast<std::uintptr_t>(r.data());
    std::cout << "\nwith reserve(8): same address = " << (r_before == r_after) << ", *q = " << *q
              << " (still valid: the block did not move)\n";

    // fix 2: keep an index, it names the same element in whatever block the vector owns now
    std::vector<int> w = {10, 20, 30};
    const std::size_t first = 0;
    w.push_back(40);
    std::cout << "with an index:   w[first] = " << w[first] << " (valid before and after the growth)\n";

    return (r_before == r_after && *q == 10 && w[first] == 10) ? 0 : 1;
}
