// CPU Pinning and a Complete Latency Experiment - slide 6: warm up, then 100000 timed iterations
// Build: make 06_measure
// This program never pins itself: it is the unpinned run that 11_perf_stat.sh counts, alone and under taskset.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <vector>

#if defined(__linux__)
#include <sched.h>
#endif

using Buffer = std::unique_ptr<std::uint64_t[]>;

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

// The code under test: 64 dependent reads. The next position depends on the value just read, so the CPU
// cannot overlap the reads; the positions come from a fixed seed, so every run does the same work.
// n must be a power of two.
static std::uint64_t work(const Buffer& data, std::size_t n) {
    thread_local std::uint64_t pos = 0x9E3779B97F4A7C15ULL;  // fixed seed
    std::uint64_t sum = 0;
    for (int hop = 0; hop < 64; ++hop) {
        std::uint64_t v = data[static_cast<std::size_t>((pos >> 40) & (n - 1))];
        sum += v;
        pos = (pos + v) * 6364136223846793005ULL + 1442695040888963407ULL;
    }
    return sum;
}

static int current_cpu() {
#if defined(__linux__)
    return sched_getcpu();
#else
    return -1;
#endif
}

int main() {
    std::size_t n = 1u << 20;                                // 8 MiB, as on slide 4
    auto data = std::make_unique_for_overwrite<std::uint64_t[]>(n);
    for (std::size_t i = 0; i < n; ++i) data[i] = i;         // first touch
    int cpu_before = current_cpu();

    // Warm up, then time every iteration on its own: keep all samples.
    for (int i = 0; i < 1000; ++i) sink(work(data, n));   // not recorded
    std::vector<double> ns(100000);         // allocated before timing
    for (double& sample : ns) {
        auto t0 = std::chrono::steady_clock::now();       // about 25 ns
        sink(work(data, n));                // 64 dependent reads
        auto t1 = std::chrono::steady_clock::now();
        sample = std::chrono::duration<double, std::nano>(t1 - t0)
                     .count();
    }
    // Timed region: no allocation, no printing, no system call.

    int cpu_after = current_cpu();
    auto [fastest, slowest] = std::minmax_element(ns.begin(), ns.end());
    std::cout << std::fixed << std::setprecision(0);
    std::cout << "samples kept: " << ns.size() << " (one per call of work)\n";
    std::cout << "fastest " << *fastest << " ns, slowest " << *slowest << " ns, this machine\n";
    std::cout << "slowest / fastest = " << (*fastest > 0 ? *slowest / *fastest : 0.0)
              << ": one number cannot describe this, 07_percentiles does\n";
    if (cpu_before >= 0) {
        std::cout << "started on CPU " << cpu_before << ", ended on CPU " << cpu_after
                  << " (not pinned: the scheduler is free to move it)\n";
    } else {
        std::cout << "on Linux this also prints the CPU at the start and at the end of the run\n";
    }
    return 0;
}
