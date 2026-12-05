// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 11: insert at the front: o(n) against o(1)
// Build: make 11_front_insert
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

// the slide's lines, for one n; returns false only if the two containers disagree
static bool front_insert(int n) {
    std::vector<int> v;  v.reserve(n);       // n is small: 64
    std::list<int>   l;
    auto tv = bench_ns([&] {                 // O(n) per insert: memmove
        v.clear();                           // keeps the capacity
        for (int i = 0; i < n; ++i) v.insert(v.begin(), i);
        sink(v.size());
    });
    auto tl = bench_ns([&] {                 // O(1) per insert: malloc
        l.clear();                           // frees every node
        for (int i = 0; i < n; ++i) l.push_front(i);
        sink(l.size());
    });

    std::cout << "  n = " << n << ": vector " << tv.median_ns / 1e3 << " us, list " << tl.median_ns / 1e3 << " us";
    if (tv.median_ns > 0.0) std::cout << ", list / vector = " << tl.median_ns / tv.median_ns;
    std::cout << "\n";
    return v.size() == l.size() && std::equal(v.begin(), v.end(), l.begin());
}

int main() {
    std::cout << "n inserts at the front, median time of the whole loop (this machine):\n";
    bool same = true;
    for (int n : {16, 64, 256, 1024, 4096, 16384}) same = front_insert(n) && same;
    std::cout << "a ratio above 1 means the vector won; find the n where it drops below 1: that is your crossover\n";
    std::cout << "O(n) per insert against O(1) per insert, and for small n the O(n) memmove is the faster one\n";
    return same ? 0 : 1;                     // the same contents is the only thing we assert
}
