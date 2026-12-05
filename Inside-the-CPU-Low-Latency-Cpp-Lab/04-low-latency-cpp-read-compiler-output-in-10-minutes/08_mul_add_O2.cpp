// Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly - slide 8: the same function at -o2
// Build: make 08_mul_add_O2
// Listing: 08_mul_add_O2.asm, the output of g++ -O2 -S -masm=intel for mul_add (bash inspect.sh)
//
// To feel the gap between -O0 and -O2 on your machine, build this file twice and compare the timings:
//   g++ -std=c++20 -O0 08_mul_add_O2.cpp -o mul_add_O0.out && ./mul_add_O0.out
//   g++ -std=c++20 -O2 08_mul_add_O2.cpp -o mul_add_O2.out && ./mul_add_O2.out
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

// At -O2: imul edi, esi / lea eax, [rdi+rdx] / ret. No stack frame, no stores, no loads.
int mul_add(int a, int b, int c) { return a * b + c; }

int main() {
    const std::size_t n = 1000000;
    std::mt19937 rng(42);
    std::vector<int> data(n);
    for (int& x : data) x = static_cast<int>(rng() % 1000);   // small values: a * b + c never overflows

    std::uint64_t expected = 0;
    for (int x : data) expected += static_cast<std::uint64_t>(x) * 3u + 1u;

    std::uint64_t got = 0;
    const BenchResult r = bench_ns([&] {
        std::uint64_t total = 0;
        for (int x : data) total += static_cast<std::uint64_t>(mul_add(x, 3, 1));
        got = total;
        sink(total);
    });

    std::cout << "mul_add over " << n << " ints, this machine, this build:\n";
    std::cout << "  min    " << r.min_ns / static_cast<double>(n) << " ns per call\n";
    std::cout << "  median " << r.median_ns / static_cast<double>(n) << " ns per call\n";
    std::cout << "build the same file with -O0 and compare: the gap is often several times\n";
    std::cout << (got == expected ? "sum correct\n" : "MISMATCH\n");
    return got == expected ? 0 : 1;
}
