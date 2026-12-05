// Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 12: the whole experiment in one program
// Build: make 12_before_after
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <cerrno>
#include <cstring>
#include <sched.h>
constexpr int kSamples = 2000;               // 2 seconds per run at one wakeup per millisecond
#else
constexpr int kSamples = 100;                // coarse sleep timers: a wakeup can take 15 ms here
#endif
constexpr int kWarmUp = 200;

struct Stats { std::uint64_t p50; std::uint64_t p99; std::uint64_t p999; std::uint64_t max; };

static std::uint64_t percentile(const std::vector<std::uint64_t>& sorted, double p) {   // slide 4
    auto n = static_cast<double>(sorted.size());
    auto rank = static_cast<std::size_t>(std::ceil(p / 100.0 * n));
    return sorted[rank == 0 ? 0 : rank - 1];
}

// warm up, the wakeup loop, one sort, the percentiles: slides 4, 7 and 8 in one function
static Stats measure(int samples) {
    std::vector<std::uint64_t> lat_us;
    lat_us.reserve(static_cast<std::size_t>(samples));
    auto next = std::chrono::steady_clock::now();
    for (int i = 0; i < kWarmUp + samples; ++i) {
        next += std::chrono::microseconds(1000);
        std::this_thread::sleep_until(next);
        auto late = std::chrono::steady_clock::now() - next;
        auto us = std::chrono::duration_cast<std::chrono::microseconds>(late).count();
        if (i >= kWarmUp) lat_us.push_back(us < 0 ? 0 : static_cast<std::uint64_t>(us));
    }
    std::sort(lat_us.begin(), lat_us.end());
    return Stats{percentile(lat_us, 50.0), percentile(lat_us, 99.0), percentile(lat_us, 99.9), lat_us.back()};
}

static void print_row(const char* name, std::uint64_t before, std::uint64_t after) {
    std::cout << "  " << std::left << std::setw(6) << name << std::right << std::setw(10) << before
              << std::setw(10) << after << "\n";
}

int main() {
    const int samples = kSamples;

    // change one thing: pin this thread to CPU 3, then measure again
    Stats before = measure(samples);             // scheduler may migrate
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(3, &set);
    int rc = sched_setaffinity(0, sizeof(set), &set);     // 1 system call, once
    if (rc != 0) {                               // fewer than 4 CPUs, or a cpuset that excludes CPU 3
        std::cout << "sched_setaffinity to CPU 3 refused: " << std::strerror(errno) << ", using CPU 0\n";
        CPU_ZERO(&set);
        CPU_SET(0, &set);
        rc = sched_setaffinity(0, sizeof(set), &set);
    }
    std::cout << (rc == 0 ? "the one change: thread pinned to one CPU\n"
                          : "the thread could not be pinned: the two columns are two unchanged runs\n");
#else
    std::cout << "this sample needs Linux: it would pin the thread with sched_setaffinity here.\n"
                 "No change was made, so any difference below is run to run noise:\n"
                 "the reason every run of a latency experiment is repeated.\n";
#endif
    Stats after = measure(samples);              // same loop, same n

    std::cout << "wakeup latency in us, " << samples << " samples per run (this machine)\n";
    std::cout << "            before     after\n";
    // compare the distributions row by row, never the averages
    print_row("p50",   before.p50,  after.p50);
    print_row("p99",   before.p99,  after.p99);
    print_row("p99.9", before.p999, after.p999);
    print_row("max",   before.max,  after.max);

    std::cout << "p99.9 of " << samples << " samples rests on very few points: repeat the run, or take 100000\n";
    std::cout << "on a quiet machine the columns look alike; with real IRQ load the tail rows differ first\n";
    return 0;
}
