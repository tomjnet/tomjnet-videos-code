// Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly - slide 12: inlining: the call that disappears
// Build: make 12_inline
// Listing: 12_inline.asm, the output of g++ -O2 -S -masm=intel for sum_sq (bash inspect.sh)
#include <iostream>

// static: nobody outside this file can call it, so after inlining the compiler deletes the original.
static int square(int x) { return x * x; }

// At -O2: imul edi, edi / imul esi, esi / lea eax, [rdi+rsi] / ret. No call, no _ZL6squarei label.
// With -fno-inline (or at -O0) the two call instructions come back.
int sum_sq(int a, int b) { return square(a) + square(b); }

int main() {
    const int cases[][3] = {{3, 4, 25}, {0, 0, 0}, {-2, 5, 29}, {10, 10, 200}};
    bool ok = true;
    for (const auto& t : cases) {
        const int r = sum_sq(t[0], t[1]);
        std::cout << "sum_sq(" << t[0] << ", " << t[1] << ") = " << r << "\n";
        if (r != t[2]) ok = false;
    }
    std::cout << "count the calls yourself:\n";
    std::cout << "  g++ -O2 -S -masm=intel 12_inline.cpp -o - | grep -c 'call.*square'\n";
    std::cout << "  g++ -O2 -fno-inline -S -masm=intel 12_inline.cpp -o - | grep -c 'call.*square'\n";
    std::cout << (ok ? "all results correct\n" : "MISMATCH\n");
    return ok ? 0 : 1;
}
