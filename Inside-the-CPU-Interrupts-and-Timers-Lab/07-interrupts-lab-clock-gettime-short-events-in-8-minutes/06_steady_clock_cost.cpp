// clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 6: the same measurement with steady_clock
// Build: make 06_steady_clock_cost
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <type_traits>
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
    // portable: steady_clock is CLOCK_MONOTONIC on Linux
    using Clock = std::chrono::steady_clock;
    constexpr int kCalls = 1'000'000;

    auto r = bench_ns([&] {
        for (int i = 0; i < kCalls; ++i) {
            auto t = Clock::now();               // same vDSO path
            sink(static_cast<std::uint64_t>(
                t.time_since_epoch().count()));
        }
    });
    double per_call_ns = r.median_ns / kCalls;   // close to slide 5

    auto w = bench_ns([&] {
        for (int i = 0; i < kCalls; ++i) {
            auto t = std::chrono::system_clock::now();   // the wall clock: CLOCK_REALTIME on Linux
            sink(static_cast<std::uint64_t>(t.time_since_epoch().count()));
        }
    });

    const char* alias = "another clock";
    if constexpr (std::is_same_v<std::chrono::high_resolution_clock, std::chrono::steady_clock>) alias = "steady_clock";
    else if constexpr (std::is_same_v<std::chrono::high_resolution_clock, std::chrono::system_clock>) alias = "system_clock";

    std::cout << "cost of one now() call, one million calls per run (this machine):\n";
    std::cout << "  steady_clock  median " << per_call_ns << " ns, best run " << r.min_ns / kCalls << " ns\n";
    std::cout << "  system_clock  median " << w.median_ns / kCalls << " ns, best run " << w.min_ns / kCalls << " ns\n";
    std::cout << "steady_clock::is_steady = " << std::boolalpha << Clock::is_steady
              << ", system_clock::is_steady = " << std::chrono::system_clock::is_steady << '\n';
    std::cout << "high_resolution_clock is an alias of " << alias
              << " in this library: for intervals, write steady_clock\n";
    return 0;
}
