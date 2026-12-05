// Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly - slide 5: add becomes one lea
// Build: make 05_add
// Listing: 05_add.asm (regenerate it with: bash inspect.sh)
#include <iostream>

// A normal function with external linkage: not static, not inline, not in an anonymous
// namespace. The compiler must emit a copy, so the label _Z3addii shows up in the output.
int add(int a, int b) { return a + b; }

int main() {
    bool ok = true;
    for (int i = -3; i <= 3; ++i) {
        const int a = i * 7;
        const int b = 40 - i;
        const int r = add(a, b);           // System V: a in edi, b in esi, result in eax
        std::cout << "add(" << a << ", " << b << ") = " << r << "\n";
        if (r != a + b) ok = false;
    }
    std::cout << "at -O2 the body is one instruction: lea eax, [rdi+rsi]\n";
    std::cout << "see it: g++ -O2 -S -masm=intel 05_add.cpp -o - (or bash inspect.sh)\n";
    std::cout << (ok ? "all results correct\n" : "MISMATCH\n");
    return ok ? 0 : 1;
}
