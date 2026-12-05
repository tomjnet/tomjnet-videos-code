// My First C++ Performance Benchmark: Measure Before You Optimize - slide 9: timer resolution: time a batch
// Build: make 09_batch
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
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

// a function of a few nanoseconds: three shifts and two multiplies (an integer hash step)
static std::uint64_t tiny(std::uint32_t x) {
    x ^= x >> 16;
    x *= 0x45d9f3bU;
    x ^= x >> 16;
    x *= 0x45d9f3bU;
    x ^= x >> 16;
    return x;
}

int main() {
    // the wrong way: one call between two clock reads measures mostly the clock
    BenchResult single = bench_ns([&] {
        sink(tiny(static_cast<std::uint32_t>(g_sink)));
    }, 3, 1001);

    // one call takes a few ns: less than reading the clock twice
    // (typically tens of ns), so time a batch and divide
    const int batch = 100'000;
    BenchResult r = bench_ns([&] {
        std::uint64_t acc = 0;
        for (int i = 0; i < batch; ++i)
            acc += tiny(static_cast<std::uint32_t>(i));
        sink(acc);                         // one sink per batch
    });
    double per_call = r.median_ns / batch; // ns per call, warm

    std::cout << "one call per sample:      median " << single.median_ns << " ns (this machine: clock overhead, or 0 when below the clock's step)\n";
    std::cout << "batch of " << batch << " calls:     median " << r.median_ns << " ns per batch (this machine)\n";
    std::cout << "per call, from the batch: " << per_call << " ns (this machine)\n";
    if (per_call > 0.0)
        std::cout << "ratio single / batched:   " << single.median_ns / per_call << "\n";
    std::cout << "inside the batch the compiler inlines tiny() and may vectorize the loop: the warm best case\n";
    return 0;
}
