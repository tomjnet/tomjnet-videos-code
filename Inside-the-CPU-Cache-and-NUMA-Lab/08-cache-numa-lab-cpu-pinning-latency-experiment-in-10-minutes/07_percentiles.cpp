// CPU Pinning and a Complete Latency Experiment - slide 7: percentiles: p50, p99, p99.9 and max
// Build: make 07_percentiles
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <numeric>
#include <vector>

using Buffer = std::unique_ptr<std::uint64_t[]>;

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

// the code under test of slide 6: 64 dependent reads at fixed seed positions; n must be a power of two
static std::uint64_t work(const Buffer& data, std::size_t n) {
    thread_local std::uint64_t pos = 0x9E3779B97F4A7C15ULL;
    std::uint64_t sum = 0;
    for (int hop = 0; hop < 64; ++hop) {
        std::uint64_t v = data[static_cast<std::size_t>((pos >> 40) & (n - 1))];
        sum += v;
        pos = (pos + v) * 6364136223846793005ULL + 1442695040888963407ULL;
    }
    return sum;
}

// the measuring loop of slide 6
static std::vector<double> measure(const Buffer& data, std::size_t n) {
    for (int i = 0; i < 1000; ++i) sink(work(data, n));
    std::vector<double> ns(100000);
    for (double& sample : ns) {
        auto t0 = std::chrono::steady_clock::now();
        sink(work(data, n));
        auto t1 = std::chrono::steady_clock::now();
        sample = std::chrono::duration<double, std::nano>(t1 - t0).count();
    }
    return ns;
}

// the same nearest rank rule as the slide, as a function, for the check below
static double nearest_rank(const std::vector<double>& sorted, double p) {
    double last = static_cast<double>(sorted.size() - 1);
    return sorted[static_cast<std::size_t>(p * last)];
}

int main() {
    std::size_t n = 1u << 20;
    auto data = std::make_unique_for_overwrite<std::uint64_t[]>(n);
    for (std::size_t i = 0; i < n; ++i) data[i] = i;
    std::vector<double> ns = measure(data, n);
    std::cout << std::fixed << std::setprecision(0);
    std::cout << "measured, this machine (" << ns.size() << " samples):\n";

    std::sort(ns.begin(), ns.end());        // once, O(n log n)
    double last = static_cast<double>(ns.size() - 1);
    auto pct = [&](double p) {              // nearest rank: one index
        return ns[static_cast<std::size_t>(p * last)];
    };
    std::cout << "p50   " << pct(0.50)  << " ns\n"    // the median
              << "p99   " << pct(0.99)  << " ns\n"    // 1 in 100
              << "p99.9 " << pct(0.999) << " ns\n"    // 1 in 1000
              << "max   " << ns.back()  << " ns\n";   // one sample

    double mean = std::accumulate(ns.begin(), ns.end(), 0.0) / static_cast<double>(ns.size());
    std::cout << "mean  " << mean << " ns: above the median, pulled up by the tail, and it names no percentile\n\n";

    // A distribution we know: 99850 calls of 1000 ns and 150 calls of 50000 ns (one slow call in about 667).
    std::vector<double> known(99850, 1000.0);
    known.insert(known.end(), 150, 50000.0);
    std::sort(known.begin(), known.end());
    double k50 = nearest_rank(known, 0.50), k99 = nearest_rank(known, 0.99), k999 = nearest_rank(known, 0.999);
    double kmean = std::accumulate(known.begin(), known.end(), 0.0) / static_cast<double>(known.size());
    std::cout << "known distribution: 99850 x 1000 ns, 150 x 50000 ns\n";
    std::cout << "p50 " << k50 << "  p99 " << k99 << "  p99.9 " << k999 << "  max " << known.back()
              << "  mean " << std::setprecision(1) << kmean << '\n';
    std::cout << "the mean moved 7 percent and hides where; p99.9 says it: one call in a thousand is 50 times slower\n";

    bool ok = k50 == 1000.0 && k99 == 1000.0 && k999 == 50000.0 && known.back() == 50000.0;
    std::cout << (ok ? "check passed\n" : "CHECK FAILED: the percentiles of the known distribution are wrong\n");
    return ok ? 0 : 1;
}
