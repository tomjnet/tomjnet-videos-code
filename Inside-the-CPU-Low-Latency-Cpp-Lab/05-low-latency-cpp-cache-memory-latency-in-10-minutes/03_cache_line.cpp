// Cache, Memory and Latency in 10 Minutes: Why Data Layout Wins - slide 3: the 64 byte cache line
// Build: make 03_cache_line
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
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
    const std::size_t n = 8000000;   // 32 MB of ints: larger than most caches

    std::vector<int> v(n, 1);        // contiguous: 4 bytes per int
    long long sum = 0;
    for (int x : v) sum += x;        // O(n), stride of 4 bytes
    // one cache line = 64 bytes = 16 ints
    // v[0] misses and loads the line: v[1] to v[15] are hits
    // sequential access: at most n / 16 misses, and the
    // prefetcher hides most of those too
    sink(static_cast<std::uint64_t>(sum));

    std::cout << "sizeof(int): " << sizeof(int) << " bytes, ints per 64 byte cache line: " << 64 / sizeof(int) << "\n";
    std::cout << "sum of " << n << " ints: " << sum << "\n";

    // The proof: read every int, then read only one int per cache line. The second loop does 16 times
    // fewer additions but touches exactly the same cache lines, so it is far from 16 times faster.
    volatile std::size_t step1 = 1, step16 = 16;   // volatile: the compiler must not specialise the stride
    auto walk = [&](std::size_t step) {
        std::uint64_t s = 0;
        for (std::size_t i = 0; i < n; i += step) s += static_cast<std::uint64_t>(v[i]);
        sink(s);
    };
    BenchResult every = bench_ns([&] { walk(step1); });
    BenchResult one_per_line = bench_ns([&] { walk(step16); });

    std::cout << "stride  1 (every int):        " << every.median_ns / 1e6 << " ms median (this machine)\n";
    std::cout << "stride 16 (one int per line): " << one_per_line.median_ns / 1e6 << " ms median (this machine)\n";
    if (one_per_line.median_ns > 0.0)
        std::cout << "16 times fewer reads, " << every.median_ns / one_per_line.median_ns
                  << " times faster (this machine): the cost follows the cache lines touched, not the ints read\n";
    return sum == static_cast<long long>(n) ? 0 : 1;          // the only thing we assert
}
