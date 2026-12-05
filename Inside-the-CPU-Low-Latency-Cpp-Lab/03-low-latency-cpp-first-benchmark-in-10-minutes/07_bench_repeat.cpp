// My First C++ Performance Benchmark: Measure Before You Optimize - slide 7: bench_ns: repeat, sort, keep min and median
// Build: make 07_bench_repeat
// Slides 6 and 7 show bench_ns wrapped to the slide width; this is the shared harness block of the series, unchanged.
// 10_opt_levels.sh builds this file at -O0, -O2 and -O3.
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

int main() {
    std::mt19937 rng(42);
    std::vector<std::uint32_t> data(1'000'000);
    for (auto& x : data) x = static_cast<std::uint32_t>(rng() % 1000);

    // the harness in one call: warm up, 21 repeats, minimum and median
    BenchResult r = bench_ns([&] {
        std::uint64_t sum = 0;
        for (auto x : data) sum += x;
        sink(sum);
    });
    std::cout << "sum of 1 000 000 elements (this machine)\n";
    std::cout << "  min:     " << r.min_ns / 1e3 << " us\n";
    std::cout << "  median:  " << r.median_ns / 1e3 << " us\n";

    // slide 8: with many more samples we can also read the tail, and see what an average hides
    const std::size_t runs = 2000;
    const std::size_t small = 50'000;
    std::vector<double> samples;
    samples.reserve(runs);
    for (std::size_t i = 0; i < runs; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        std::uint64_t sum = 0;
        for (std::size_t k = 0; k < small; ++k) sum += data[k];
        sink(sum);
        auto t1 = std::chrono::steady_clock::now();
        samples.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count());
    }
    std::sort(samples.begin(), samples.end());
    double total = 0.0;
    for (double s : samples) total += s;

    std::cout << "sum of 50 000 elements, 2000 samples (this machine)\n";
    std::cout << "  min:     " << samples.front() << " ns\n";
    std::cout << "  median:  " << samples[samples.size() / 2] << " ns\n";
    std::cout << "  average: " << total / static_cast<double>(samples.size()) << " ns\n";
    std::cout << "  p99:     " << samples[samples.size() * 99 / 100] << " ns\n";
    std::cout << "  max:     " << samples.back() << " ns\n";
    std::cout << "noise only adds time: compare versions with the min, describe behaviour with the median and p99\n";
    return 0;
}
