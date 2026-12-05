// Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 9: two private counters
// Build: make 09_private_counters
// Timings are from this machine and this run; read your own ratio on real Linux hardware.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

#if defined(_MSC_VER)
#pragma warning(disable : 4324)             // "structure was padded due to alignment specifier": that is the point
#endif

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

static constexpr int kIters = 2000000;      // adds per thread, per run
static constexpr int kRuns = 1 + 5;         // bench_ns below: 1 warm up plus 5 timed runs

// the version of slide 8, for the comparison: one counter, two writers
static BenchResult shared_counter(std::uint64_t& total) {
    std::atomic<std::uint64_t> shared{0};
    auto work = [&] {
        for (int i = 0; i < kIters; ++i)
            shared.fetch_add(1, std::memory_order_relaxed);
    };
    auto t = bench_ns([&] {
        std::thread a(work), b(work);
        a.join(); b.join();
    }, 1, 5);
    total = shared.load();
    sink(total);
    return t;
}

int main() {
    std::cout << "logical CPUs: " << std::thread::hardware_concurrency() << "\n";

    struct alignas(64) Counter { std::atomic<std::uint64_t> n{0}; };
    Counter mine[2];                        // two lines, one writer each
    auto work = [&](int id) {
        for (int i = 0; i < kIters; ++i)
            mine[id].n.fetch_add(1, std::memory_order_relaxed);
    };                                      // line stays Modified: L1 hits
    auto t = bench_ns([&] {
        std::thread a(work, 0), b(work, 1); // zero coherence traffic
        a.join(); b.join();
    }, 1, 5);
    sink(mine[0].n.load() + mine[1].n.load());  // same total, summed late

    std::uint64_t shared_total = 0;
    const BenchResult s = shared_counter(shared_total);
    const std::uint64_t private_total = mine[0].n.load() + mine[1].n.load();
    const std::uint64_t expected = static_cast<std::uint64_t>(kRuns) * 2u * static_cast<std::uint64_t>(kIters);
    const auto distance = reinterpret_cast<std::uintptr_t>(&mine[1]) - reinterpret_cast<std::uintptr_t>(&mine[0]);

    std::cout << "sizeof(Counter) " << sizeof(Counter) << ", distance between the two counters " << distance
              << " bytes: one cache line each\n"
              << std::fixed << std::setprecision(2)
              << "one shared counter    : median " << s.median_ns / 1e6 << " ms, min " << s.min_ns / 1e6
              << " ms (this machine)\n"
              << "two private counters  : median " << t.median_ns / 1e6 << " ms, min " << t.min_ns / 1e6
              << " ms (this machine)\n"
              << "ratio shared / private: " << s.median_ns / t.median_ns << " (this machine)\n"
              << "totals: shared " << shared_total << ", private " << private_total
              << ", expected " << expected << "\n"
              << "an uncontended atomic is cheap; sharing a written line is what costs\n";
    return (shared_total == expected && private_total == expected && distance == 64) ? 0 : 1;
}
