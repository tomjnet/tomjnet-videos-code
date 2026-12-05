// Branch Prediction in 10 Minutes: Why Some if Statements Are Expensive - slide 3: a branch in the compiler output
// Build: make 03_branch
// The C++ that 03_branch.asm came from. inspect.sh regenerates the listing.
#include <iostream>

static int g_calls = 0;

void on_big(int x);
void check(int x);

// not static and not tiny, so at -O2 it stays a real call and check() keeps its cmp plus jg
void on_big(int x) {
    ++g_calls;
    std::cout << "  on_big(" << x << ") called, call number " << g_calls << "\n";
}

void check(int x) { if (x >= 128) on_big(x); }

int main() {
    const int values[] = {5, 127, 128, 200, 64, 255};
    for (int x : values) {
        std::cout << "check(" << x << ")\n";
        check(x);                          // cmp edi, 127 then jg: taken only when x >= 128
    }
    std::cout << "taken " << g_calls << " times out of 6: every call was one cmp plus one conditional jump\n";
    return g_calls == 3 ? 0 : 1;
}
