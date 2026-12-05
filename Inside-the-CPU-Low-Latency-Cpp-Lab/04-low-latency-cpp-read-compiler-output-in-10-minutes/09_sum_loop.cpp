// Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly - slide 9: a loop: the sum of an array
// Build: make 09_sum_loop
// Listing: 09_sum_loop.asm, the output of g++ -O2 -S -masm=intel for sum (bash inspect.sh)
#include <iostream>
#include <numeric>
#include <vector>

// p arrives in rdi, n in esi, the total grows in eax.
// In the listing, look for the compare and the backward jump: cmp rdi, rdx / jne .L6
int sum(const int* p, int n) {
    int total = 0;
    for (int i = 0; i < n; ++i) total += p[i];
    return total;
}

int main() {
    std::vector<int> v(1000);
    std::iota(v.begin(), v.end(), 1);                       // 1, 2, 3 up to 1000

    const int all = sum(v.data(), static_cast<int>(v.size()));
    const int first_ten = sum(v.data(), 10);
    const int none = sum(v.data(), 0);                      // the guard: test esi, esi / jle

    std::cout << "sum of 1 to 1000 = " << all << " (expected 500500)\n";
    std::cout << "sum of 1 to 10   = " << first_ten << " (expected 55)\n";
    std::cout << "sum of nothing   = " << none << " (expected 0)\n";
    std::cout << "loop body at -O2: add eax, [rdi] / add rdi, 4 / cmp rdi, rdx / jne\n";

    const bool ok = all == 500500 && first_ten == 55 && none == 0;
    std::cout << (ok ? "all results correct\n" : "MISMATCH\n");
    return ok ? 0 : 1;
}
