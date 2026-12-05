// clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 5: the cost of one call, per clock
// Build: make 05_clock_cost
#include <iostream>

#if defined(__linux__)
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>
#include <time.h>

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

// cost of one call: a million calls, divided by a million
static double cost_ns(clockid_t id) {
    constexpr int kCalls = 1'000'000;
    timespec ts{};
    auto r = bench_ns([&] {
        for (int i = 0; i < kCalls; ++i) {
            clock_gettime(id, &ts);          // vDSO: no system call
            sink(static_cast<std::uint64_t>(ts.tv_nsec));
        }
    });
    return r.median_ns / kCalls;             // typical: 15 to 30 ns
}
#endif

int main() {
#if defined(__linux__)
    std::ifstream f("/sys/devices/system/clocksource/clocksource0/current_clocksource");
    std::string source;
    if (f && std::getline(f, source)) std::cout << "current clocksource: " << source << '\n';
    else std::cout << "current clocksource: not readable here (on real hardware: usually tsc)\n";

    std::cout << "cost of one clock_gettime call, median of 21 runs of one million calls (this machine):\n";
    std::cout << "  CLOCK_REALTIME      " << cost_ns(CLOCK_REALTIME) << " ns\n";
    std::cout << "  CLOCK_MONOTONIC     " << cost_ns(CLOCK_MONOTONIC) << " ns\n";
    std::cout << "  CLOCK_MONOTONIC_RAW " << cost_ns(CLOCK_MONOTONIC_RAW) << " ns\n";
    std::cout << "tens of ns: the vDSO answered in user mode. Hundreds of ns: a real system call,\n"
                 "which means the clocksource is not the TSC or the kernel is old\n";
#else
    std::cout << "this sample needs Linux: the cost of one clock_gettime call for CLOCK_REALTIME,\n"
                 "CLOCK_MONOTONIC and CLOCK_MONOTONIC_RAW; 06_steady_clock_cost is the portable version\n";
#endif
    return 0;
}
