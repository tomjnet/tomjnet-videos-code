// Cache, Memory and Latency in 10 Minutes: Why Data Layout Wins - slide 7: measuring the list honestly
// Build: make 07_vector_vs_list
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <list>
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

template <class C>
static std::uint64_t sum(const C& c) {                 // the same O(n) loop for every container
    std::uint64_t s = 0;
    for (int x : c) s += static_cast<std::uint64_t>(x);
    return s;
}

// share of steps where the next node sits within `reach` bytes of the current one
static double near_steps(const std::list<int>& l, std::uintptr_t reach) {
    std::size_t near_count = 0, steps = 0;
    std::uintptr_t prev = 0;
    for (const int& x : l) {
        const auto here = reinterpret_cast<std::uintptr_t>(&x);
        if (steps > 0 && (here > prev ? here - prev : prev - here) <= reach) ++near_count;
        prev = here;
        ++steps;
    }
    return steps > 1 ? 100.0 * static_cast<double>(near_count) / static_cast<double>(steps - 1) : 0.0;
}

int main() {
    const std::size_t n = 500000;
    std::mt19937 rng(12345);                // fixed seed: every run does the same work

    std::vector<int> v(n);                  // values 0 .. n-1
    std::iota(v.begin(), v.end(), 0);
    std::shuffle(v.begin(), v.end(), rng);  // in random order
    std::list<int> fresh(v.begin(), v.end());   // nodes allocated in
                                            // order: nearly contiguous
    std::list<int> aged = fresh;
    aged.sort();                            // relinks the nodes: now
                                            // traversal jumps in memory
    auto tv = bench_ns([&] { sink(sum(v)); });      // O(n), streams
    auto tf = bench_ns([&] { sink(sum(fresh)); });  // O(n), lucky
    auto ta = bench_ns([&] { sink(sum(aged)); });   // O(n), misses

    std::cout << "elements: " << n << "\n";
    std::cout << "next node within 64 bytes (a cache line): fresh list " << near_steps(fresh, 64) << " %, aged list "
              << near_steps(aged, 64) << " %\n";
    std::cout << "next node within 4096 bytes (a page):     fresh list " << near_steps(fresh, 4096) << " %, aged list "
              << near_steps(aged, 4096) << " %\n";
    std::cout << "(how sequential a fresh list is depends on the allocator; the aged list is scattered everywhere)\n";
    std::cout << "std::vector: " << tv.median_ns / 1e6 << " ms median (this machine)\n";
    std::cout << "fresh list:  " << tf.median_ns / 1e6 << " ms median (this machine)\n";
    std::cout << "aged list:   " << ta.median_ns / 1e6 << " ms median (this machine)\n";
    if (tv.median_ns > 0.0)
        std::cout << "fresh / vector: " << tf.median_ns / tv.median_ns << " times, aged / vector: "
                  << ta.median_ns / tv.median_ns << " times\n";
    std::cout << "same O(n) sum, same result: only the position of the nodes in memory changed\n";
    const std::uint64_t sv = sum(v), sf = sum(fresh), sa = sum(aged);
    return (sv == sf && sf == sa) ? 0 : 1;  // the only thing we assert
}
