// Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly - slide 11: max becomes cmov: no branch
// Build: make 11_max_cmov
// Listing: 11_max_cmov.asm, the output of g++ -O2 -S -masm=intel for max_of (bash inspect.sh)
#include <iostream>

// At -O2 there is a cmp and no jump: mov eax, esi / cmovge eax, edi.
// A conditional move has nothing to predict, so nothing to mispredict (episode 6).
int max_of(int a, int b) { return a > b ? a : b; }

int main() {
    const int cases[][3] = {{1, 2, 2}, {2, 1, 2}, {-7, -9, -7}, {5, 5, 5}, {0, -1, 0}};
    bool ok = true;
    for (const auto& t : cases) {
        const int r = max_of(t[0], t[1]);
        std::cout << "max_of(" << t[0] << ", " << t[1] << ") = " << r << "\n";
        if (r != t[2]) ok = false;
    }
    std::cout << "two shapes to recognize: cmp + jump is a branch, cmp + cmov is branchless\n";
    std::cout << "at -O0 the same function has a jle and a jmp: g++ -O0 -S -masm=intel 11_max_cmov.cpp -o -\n";
    std::cout << (ok ? "all results correct\n" : "MISMATCH\n");
    return ok ? 0 : 1;
}
