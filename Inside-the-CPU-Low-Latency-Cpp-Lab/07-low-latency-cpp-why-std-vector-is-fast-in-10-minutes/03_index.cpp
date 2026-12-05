// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 3: an index is two instructions
// Build: make 03_index
// The slide shows compiler output, kept next to this file as 03_index.asm. These are the two functions it
// came from; inspect.sh regenerates the listing with your compiler.
#include <cstddef>
#include <iostream>
#include <vector>

int at_vec(const std::vector<int>& v, std::size_t i);
int at_ptr(const int* p, std::size_t i);

// not static and not inline, so the compiler has to emit them and the listing has something to show
int at_vec(const std::vector<int>& v, std::size_t i) { return v[i]; }   // two loads: begin, then begin[i]
int at_ptr(const int* p, std::size_t i) { return p[i]; }                // one load: p[i]

int main() {
    std::vector<int> v = {10, 20, 30, 40, 50};

    std::cout << "sizeof(std::vector<int>) = " << sizeof(v) << " bytes, sizeof(int*) = " << sizeof(int*)
              << " bytes: three pointers\n";
    std::cout << "size " << v.size() << ", capacity " << v.capacity() << "\n";

    int a = at_vec(v, 3);              // through the vector object
    int b = at_ptr(v.data(), 3);       // through the raw pointer to the same block
    std::cout << "at_vec(v, 3) = " << a << "\n";
    std::cout << "at_ptr(v.data(), 3) = " << b << "\n";
    std::cout << "same element, the vector costs one more mov: see 03_index.asm, or run inspect.sh\n";
    return a == b ? 0 : 1;
}
