// clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 9: subtract the overhead, keep min and median
// Build: make 09_subtract_overhead
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <vector>

using Clock = std::chrono::steady_clock;

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the event cannot be deleted

static double ns_between(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::nano>(b - a).count();
}

static std::uint64_t g_x = 88172645463325252ULL;
static void event() {                            // 64 xorshift steps: about 100 ns
    std::uint64_t x = g_x;
    for (int i = 0; i < 64; ++i) { x ^= x << 13; x ^= x >> 7; x ^= x << 17; }
    g_x = x;
    sink(x);
}

static double median_of_empty_pairs() {          // the cost of the measurement itself
    std::vector<double> gaps;
    gaps.reserve(10001);
    for (int i = 0; i < 10001; ++i) {
        auto t0 = Clock::now();
        auto t1 = Clock::now();
        gaps.push_back(ns_between(t0, t1));
    }
    std::sort(gaps.begin(), gaps.end());
    return gaps[gaps.size() / 2];
}

int main() {
    for (int i = 0; i < 1000; ++i) event();      // warm up

    // medium events (about 100 ns): subtract the clock, keep many
    double overhead = median_of_empty_pairs();   // now(); now();
    std::vector<double> samples;
    for (int i = 0; i < 10'000; ++i) {
        auto t0 = Clock::now();
        event();                                 // about 100 ns
        auto t1 = Clock::now();
        samples.push_back(ns_between(t0, t1) - overhead);
    }
    std::sort(samples.begin(), samples.end());
    double min_ns = samples.front();             // the best case
    double median_ns = samples[samples.size() / 2];

    const double mean_ns = std::accumulate(samples.begin(), samples.end(), 0.0) / static_cast<double>(samples.size());
    std::cout << "overhead of an empty read pair: " << overhead << " ns (this machine)\n";
    std::cout << "event, overhead subtracted, " << samples.size() << " samples (this machine):\n";
    std::cout << "  minimum " << min_ns << " ns   the run nothing disturbed\n";
    std::cout << "  median  " << median_ns << " ns   the typical run\n";
    std::cout << "  mean    " << mean_ns << " ns   pulled up by the outliers\n";
    std::cout << "  maximum " << samples.back() << " ns   a tick, an interrupt or a migration landed inside\n";
    std::cout << "without the subtraction the median would read " << median_ns + overhead << " ns\n";
    if (overhead <= 0.0) {
        std::cout << "an overhead of 0 ns means the clock steps in units coarser than one read (100 ns is typical in a\n"
                     "virtual machine such as WSL): the samples are quantized, so trust the mean and the batch of\n"
                     "slide 8 here, and take the distribution on real Linux hardware\n";
    }
    return 0;
}
