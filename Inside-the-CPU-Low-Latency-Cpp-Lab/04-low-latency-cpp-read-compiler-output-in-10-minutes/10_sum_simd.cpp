// Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly - slide 10: at -o3 the loop becomes simd
// Build: make 10_sum_simd
// Listing: 10_sum_simd.asm, the hot loop of g++ -O3 -S -masm=intel for sum (bash inspect.sh)
//
// The Makefile builds at -O2. To see the vectorized version on your machine:
//   g++ -std=c++20 -O3 10_sum_simd.cpp -o sum_O3.out && ./sum_O3.out
//   g++ -std=c++20 -O3 -march=native 10_sum_simd.cpp -o sum_native.out && ./sum_native.out
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

struct BenchResult { double min_ns; double median_ns; };

template <class F>
static BenchResult bench_ns(F&& f, int warmup = 3, int repeats = 21) {
    for (int i = 0; i < warmup; ++i) f();                     // warm up: caches, branch predictor, page faults
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(repeats));
    for (int i = 0; i < repeats; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        f();
        auto t1 = std::chrono::steady_clock::now();
        samples.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count());
    }
    std::sort(samples.begin(), samples.end());
    return BenchResult{samples.front(), samples[samples.size() / 2]};
}

// The same source as slide 9. At -O3 the hot loop uses xmm registers: movdqu loads four ints,
// paddd adds four lanes at once. With -march=native the registers may become ymm: eight ints.
int sum(const int* p, int n) {
    int total = 0;
    for (int i = 0; i < n; ++i) total += p[i];
    return total;
}

int main() {
    const std::size_t n = 1000003;                           // not a multiple of 4: the leftovers matter
    std::mt19937 rng(42);
    std::vector<int> data(n);
    for (int& x : data) x = static_cast<int>(rng() % 100);   // small values: the int total cannot overflow

    long long expected = 0;
    for (int x : data) expected += x;

    int got = 0;
    const BenchResult r = bench_ns([&] {
        got = sum(data.data(), static_cast<int>(n));
        sink(static_cast<std::uint64_t>(got));
    });

    std::cout << "sum of " << n << " ints = " << got << " (expected " << expected << ")\n";
    std::cout << "this machine, this build:\n";
    std::cout << "  min    " << r.min_ns / static_cast<double>(n) << " ns per element\n";
    std::cout << "  median " << r.median_ns / static_cast<double>(n) << " ns per element\n";
    std::cout << "rebuild with -O3, then with -O3 -march=native, and compare your own numbers\n";

    const bool ok = static_cast<long long>(got) == expected;
    std::cout << (ok ? "sum correct\n" : "MISMATCH\n");
    return ok ? 0 : 1;
}
