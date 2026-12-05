// My First C++ Performance Benchmark: Measure Before You Optimize - slide 4: the naive benchmark reports zero
// Build: make 04_naive_zero
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

// fixed seed: two runs and two toolchains sum the same numbers
static std::vector<std::uint32_t> make_data(std::size_t n) {
    std::mt19937 rng(42);
    std::vector<std::uint32_t> v(n);
    for (auto& x : v) x = static_cast<std::uint32_t>(rng() % 1000);
    return v;
}

template <class T>
static long long ns_between(T a, T b) {
    return static_cast<long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count());
}

int main() {
    std::vector<std::uint32_t> data = make_data(1'000'000);

    auto t0 = std::chrono::steady_clock::now();
    std::uint64_t sum = 0;
    for (auto x : data) sum += x;          // O(n): a million adds
    auto t1 = std::chrono::steady_clock::now();
    std::cout << ns_between(t0, t1) << " ns\n";

    // sum is never read: at -O2 the optimizer deletes the loop
    // and the timer reports about zero, for any n
    static_cast<void>(sum);                // silences the unused warning; still not an observable use

    std::cout << "^ naive: the result is never read (this machine; an optimized build prints about zero)\n";

    // the same loop with its result handed to sink(): now the work has to happen (slide 5)
    auto t2 = std::chrono::steady_clock::now();
    std::uint64_t kept = 0;
    for (auto x : data) kept += x;
    sink(kept);
    auto t3 = std::chrono::steady_clock::now();
    std::cout << ns_between(t2, t3) << " ns\n";
    std::cout << "^ same loop, result kept alive: sum = " << kept << " (this machine)\n";
    std::cout << "build with -O0 and both numbers are large: the deleted loop is an optimizer effect\n";
    return 0;
}
