// Cache, Memory and Latency in 10 Minutes: Why Data Layout Wins - slide 4: locality and the prefetcher
// Build: make 04_locality
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <random>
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
    const std::size_t n = 4000000;                // 16 MB of values plus 16 MB of indexes
    std::mt19937 rng(12345);                      // fixed seed: every run does the same work
    std::vector<std::uint32_t> v(n);
    for (std::size_t i = 0; i < n; ++i) v[i] = static_cast<std::uint32_t>(i % 7);
    std::uint64_t last = 0;                       // the sum of the most recent walk, for the check below

    // same vector, same n reads, same sum: only the order changes
    std::vector<std::uint32_t> order(n);      // 0, 1, 2 ... n-1
    std::iota(order.begin(), order.end(), 0u);
    auto walk = [&] {                         // O(n) both times
        std::uint64_t s = 0;
        for (std::uint32_t i : order) s += v[i];
        sink(s);
        last = s;
    };
    auto seq = bench_ns(walk);                // stride 1: prefetched
    const std::uint64_t sum_seq = last;
    std::shuffle(order.begin(), order.end(), rng);
    auto rnd = bench_ns(walk);                // random: a miss per read
    const std::uint64_t sum_rnd = last;

    std::cout << "elements: " << n << " (" << n * sizeof(std::uint32_t) / (1024 * 1024) << " MB)\n";
    std::cout << "sequential order: sum " << sum_seq << ", " << seq.median_ns / 1e6 << " ms median, "
              << seq.median_ns / static_cast<double>(n) << " ns per read (this machine)\n";
    std::cout << "shuffled order:   sum " << sum_rnd << ", " << rnd.median_ns / 1e6 << " ms median, "
              << rnd.median_ns / static_cast<double>(n) << " ns per read (this machine)\n";
    if (seq.median_ns > 0.0) std::cout << "shuffled / sequential: " << rnd.median_ns / seq.median_ns << " times\n";
    std::cout << "same elements, same sum, same O(n): only spatial locality and the prefetcher changed\n";
    return sum_seq == sum_rnd ? 0 : 1;        // the only thing we assert
}
