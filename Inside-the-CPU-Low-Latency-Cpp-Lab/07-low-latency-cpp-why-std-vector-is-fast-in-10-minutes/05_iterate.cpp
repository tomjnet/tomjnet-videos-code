// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 5: iteration streams through cache lines
// Build: make 05_iterate
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <list>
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
    const std::size_t n = 1000000;

    std::vector<int> v(n, 1);            // 4 bytes each, side by side
    std::uint64_t sum = 0;
    auto r = bench_ns([&] {
        sum = 0;
        for (int x : v) sum += x;        // O(n): 16 ints per cache line,
        sink(sum);                       // the prefetcher stays ahead
    });
    // at most one miss per 64 bytes; a std::list can miss per node

    // the contrast: the same sum over a list whose nodes are NOT in address order any more
    std::list<int> l;
    for (std::size_t i = 0; i < n; ++i) {            // alternate front and back so neighbours in the list
        if (i % 2 == 0) l.push_back(1);              // are not neighbours in memory
        else l.push_front(1);
    }
    std::uint64_t list_sum = 0;
    auto rl = bench_ns([&] {
        list_sum = 0;
        for (int x : l) list_sum += x;
        sink(list_sum);
    });

    std::cout << "elements: " << n << ", sizeof(int) = " << sizeof(int) << ", ints per 64 byte cache line: "
              << 64 / sizeof(int) << "\n";
    std::cout << "vector sum " << sum << ": median " << r.median_ns / 1e6 << " ms, min " << r.min_ns / 1e6
              << " ms (this machine)\n";
    std::cout << "list sum   " << list_sum << ": median " << rl.median_ns / 1e6 << " ms, min " << rl.min_ns / 1e6
              << " ms (this machine)\n";
    if (r.median_ns > 0.0) std::cout << "list / vector: " << rl.median_ns / r.median_ns << " times (this machine)\n";
    std::cout << "same O(n), same result; the vector streams through cache lines, the list hops between nodes\n";
    return sum == list_sum ? 0 : 1;      // the same result is the only thing we assert
}
