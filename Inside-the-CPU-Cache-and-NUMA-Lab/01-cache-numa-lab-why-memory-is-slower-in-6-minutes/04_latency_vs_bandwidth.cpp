// Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes - slide 4: latency is not bandwidth
// Build: make 04_latency_vs_bandwidth
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <utility>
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

// the latency side of the comparison: the chain and the chase of slides 5 and 6
static std::vector<std::uint32_t> make_chain(std::size_t slots) {
    std::vector<std::uint32_t> next(slots);
    std::iota(next.begin(), next.end(), 0u);
    std::mt19937 rng(42);
    for (std::size_t i = slots - 1; i > 0; --i) {
        std::size_t j = rng() % i;
        std::swap(next[i], next[j]);
    }
    return next;
}

static std::uint32_t chase(const std::vector<std::uint32_t>& next, std::uint32_t i, std::size_t hops) {
    for (std::size_t h = 0; h < hops; ++h) i = next[i];
    return i;
}

int main() {
    // bandwidth: bytes per second of one big sequential copy
    std::vector<char> src(64u << 20, 1), dst(64u << 20);
    auto copy = bench_ns([&] {
        std::memcpy(dst.data(), src.data(), src.size());
        sink(std::uint64_t(dst[4096]));
    });
    double gb_per_s = (64.0 / 1024.0) / (copy.median_ns * 1e-9);
    // typical DRAM: tens of GB per second, yet about 100 ns per miss
    // latency: how long ONE access waits; bandwidth: bytes per second
    // 100 ns at 3 GHz is about 300 cycles of a core doing nothing

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "bandwidth, this machine: 64 MiB copied in " << copy.median_ns / 1e6 << " ms (median), "
              << gb_per_s << " GiB per second\n";
    double line_ns = 64.0 / (gb_per_s * 1024.0 * 1024.0 * 1024.0) * 1e9;
    std::cout << "  at that rate one 64 byte cache line costs " << line_ns << " ns of a running stream\n";

    // latency: dependent accesses over 64 MiB, one at a time, nothing to stream
    const std::size_t hops = std::size_t{1} << 19;
    std::vector<std::uint32_t> next = make_chain((std::size_t{64} << 20) / sizeof(std::uint32_t));
    std::uint32_t pos = 0;
    auto walk = bench_ns([&] {
        pos = chase(next, pos, hops);
        sink(pos);
    }, 1, 7);
    double ns_per_hop = walk.median_ns / static_cast<double>(hops);
    std::cout << "latency, this machine: " << ns_per_hop << " ns per dependent access over 64 MiB\n";
    std::cout << "  ratio, this machine: one isolated access costs " << ns_per_hop / line_ns
              << " times a streamed cache line\n";
    std::cout << "same DRAM, two numbers: a stream is limited by bandwidth, a chase by latency\n";
    std::cout << "timings from a VM or a busy machine are noisy: repeat on real Linux hardware\n";
    return 0;
}
