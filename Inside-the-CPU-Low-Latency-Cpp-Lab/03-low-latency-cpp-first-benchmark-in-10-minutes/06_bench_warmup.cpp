// My First C++ Performance Benchmark: Measure Before You Optimize - slide 6: bench_ns: warm up first
// Build: make 06_bench_warmup
// Slides 6 and 7 show bench_ns wrapped to the slide width; this is the shared harness block of the series, unchanged.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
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
    // 16 MB that nobody has touched yet: the operating system maps each page on the first write (a page fault)
    const std::size_t n = 4'000'000;
    std::unique_ptr<std::uint32_t[]> buf(new std::uint32_t[n]);

    auto work = [&] {
        std::uint64_t sum = 0;
        for (std::size_t i = 0; i < n; ++i) buf[i] = static_cast<std::uint32_t>(i);
        for (std::size_t i = 0; i < n; ++i) sum += buf[i];
        sink(sum);
    };

    // what bench_ns throws away: time the first runs one by one
    std::cout << "the first runs, timed one by one (this machine):\n";
    for (int run = 1; run <= 6; ++run) {
        auto t0 = std::chrono::steady_clock::now();
        work();
        auto t1 = std::chrono::steady_clock::now();
        std::cout << "  run " << run << ": " << std::chrono::duration<double, std::milli>(t1 - t0).count() << " ms\n";
    }
    std::cout << "run 1 pays for the page faults and the cold cache; later runs settle\n";

    BenchResult r = bench_ns(work);        // 3 untimed warm up runs, then 21 timed ones
    std::cout << "bench_ns: min " << r.min_ns / 1e6 << " ms, median " << r.median_ns / 1e6 << " ms (this machine)\n";
    return 0;
}
