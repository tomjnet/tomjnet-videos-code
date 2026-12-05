// clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 8: the right way: batching
// Build: make 08_batching
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>

using Clock = std::chrono::steady_clock;

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

static double ns_between(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration<double, std::nano>(b - a).count();
}

int main() {
    std::uint64_t x = 88172645463325252ULL;
    auto step = [&] {                            // xorshift: ~1 ns
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
    };

    // RIGHT: one pair of reads around many events
    constexpr int kBatch = 1'000'000;
    auto t0 = Clock::now();
    for (int i = 0; i < kBatch; ++i) step();     // 1M events
    auto t1 = Clock::now();
    sink(x);                                     // keep the work
    // clock cost is paid once, then divided by 1M
    double per_event_ns = ns_between(t0, t1) / kBatch;

    std::cout << "first batch of " << kBatch << " steps: " << per_event_ns << " ns per step (this machine)\n";

    // repeat the batch and keep the best run, then make the event one step longer: the change is visible
    double best_one = 1e18;
    double best_two = 1e18;
    for (int run = 0; run < 21; ++run) {
        auto a = Clock::now();
        for (int i = 0; i < kBatch; ++i) step();
        auto b = Clock::now();
        sink(x);
        best_one = std::min(best_one, ns_between(a, b) / kBatch);
        a = Clock::now();
        for (int i = 0; i < kBatch; ++i) { step(); step(); }
        b = Clock::now();
        sink(x);
        best_two = std::min(best_two, ns_between(a, b) / kBatch);
    }
    std::cout << "best of 21 batches, event = one step:  " << best_one << " ns per event\n";
    std::cout << "best of 21 batches, event = two steps: " << best_two << " ns per event\n";
    std::cout << "ratio " << best_two / best_one << " on this machine: a change of about 1 ns is now visible,\n"
                 "because the two clock reads are shared by one million events\n";
    std::cout << "a batch is an average: one slow event is diluted, so the tail needs slide 9\n";
    return 0;
}
