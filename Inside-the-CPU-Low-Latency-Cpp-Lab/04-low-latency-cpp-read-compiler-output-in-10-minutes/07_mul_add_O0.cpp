// Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly - slide 7: the same function at -o0
// Build: make 07_mul_add_O0
// Listing: 07_mul_add_O0.asm, the output of g++ -O0 -S -masm=intel for mul_add (bash inspect.sh)
#include <iostream>

// At -O0 every variable gets a home on the stack: a, b and c are stored to
// [rbp-4], [rbp-8], [rbp-12] and loaded back. 12 instructions, most of them stack traffic.
int mul_add(int a, int b, int c) { return a * b + c; }

int main() {
    const int cases[][4] = {{2, 3, 4, 10}, {-5, 6, 1, -29}, {0, 99, 7, 7}, {12, 12, 0, 144}, {7, -7, 49, 0}};
    bool ok = true;
    for (const auto& t : cases) {
        const int r = mul_add(t[0], t[1], t[2]);   // a in edi, b in esi, c in edx
        std::cout << t[0] << " * " << t[1] << " + " << t[2] << " = " << r << "\n";
        if (r != t[3]) ok = false;
    }
    std::cout << "the result is the same at every optimization level; only the instructions change\n";
    std::cout << "see the -O0 version: g++ -O0 -S -masm=intel 07_mul_add_O0.cpp -o -\n";
    std::cout << (ok ? "all results correct\n" : "MISMATCH\n");
    return ok ? 0 : 1;
}
