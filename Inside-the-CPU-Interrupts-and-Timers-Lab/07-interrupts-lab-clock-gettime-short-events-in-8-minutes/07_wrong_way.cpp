// clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 7: the wrong way: one read pair, one tiny event
// Build: make 07_wrong_way
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <vector>

using Clock = std::chrono::steady_clock;

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the step cannot be deleted

static double ns_between(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::nano>(b - a).count();
}

static double median(std::vector<double>& v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

static double mean(const std::vector<double>& v) {
    return std::accumulate(v.begin(), v.end(), 0.0) / static_cast<double>(v.size());
}

int main() {
    // WRONG: two clock reads around an event of about 1 ns
    std::uint64_t x = 88172645463325252ULL;
    auto step = [&] {                            // xorshift: ~1 ns
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    };

    auto t0 = Clock::now();
    step();                                      // the event
    auto t1 = Clock::now();
    double one_ns = ns_between(t0, t1);
    // reads 20 to 40 ns: that is the clock, not the event

    std::cout << "one read pair around one xorshift step: " << one_ns << " ns (this machine, cold)\n";

    // the proof: the same pair around one step, around two steps and around nothing at all
    constexpr std::size_t kSamples = 100001;
    std::vector<double> with_event, with_two, with_nothing;
    with_event.reserve(kSamples);
    with_two.reserve(kSamples);
    with_nothing.reserve(kSamples);
    for (std::size_t i = 0; i < kSamples; ++i) {
        auto a = Clock::now();
        step();
        auto b = Clock::now();
        with_event.push_back(ns_between(a, b));
        a = Clock::now();
        step();
        step();
        b = Clock::now();
        with_two.push_back(ns_between(a, b));
        a = Clock::now();
        b = Clock::now();
        with_nothing.push_back(ns_between(a, b));
    }
    sink(x);
    std::cout << kSamples << " read pairs of each kind (this machine):\n";
    std::cout << "  around one step:  mean " << mean(with_event) << " ns, median " << median(with_event) << " ns\n";
    std::cout << "  around two steps: mean " << mean(with_two) << " ns, median " << median(with_two) << " ns\n";
    std::cout << "  around nothing:   mean " << mean(with_nothing) << " ns, median " << median(with_nothing) << " ns\n";
    std::cout << "the three rows are the clock: the event is lost below the floor, so batch it (slide 8)\n";
    std::cout << "medians of 0 or 100 ns mean the clock steps in 100 ns units (typical in a virtual machine\n"
                 "such as WSL, and on Windows): one more reason a single read pair cannot see 1 ns\n";
    return 0;
}
