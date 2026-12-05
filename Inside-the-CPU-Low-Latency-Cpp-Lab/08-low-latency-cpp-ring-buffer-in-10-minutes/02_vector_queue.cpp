// Build a Ring Buffer in C++: Low Latency Queue Basics - slide 2: the queue that shifts
// Build: make 02_vector_queue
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
static BenchResult bench_ns(F&& f, int warmup = 2, int repeats = 11) {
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
    std::vector<int> q{10, 20, 30, 40, 50};
    q.reserve(8);             // not on the slide: room for the push, as in the figure (8 slots)
    q.push_back(60);         // enqueue at the back: O(1) amortized
    int first = q.front();    // oldest element: O(1)
    q.erase(q.begin());       // dequeue: O(n), every element shifts
    // n elements queued: each dequeue copies n - 1 of them
    // a ring buffer moves a head index instead: O(1), no copies

    std::cout << "dequeued " << first << ", queue is now:";
    for (int x : q) std::cout << " " << x;
    std::cout << "\n";

    // the claim, measured: drain n queued elements by shifting, then by moving a head index
    const std::size_t n = 8000;
    std::uint64_t sum_shift = 0, sum_index = 0;
    BenchResult shift = bench_ns([&] {
        std::vector<int> v(n, 1);
        std::uint64_t s = 0;
        while (!v.empty()) {
            s += static_cast<std::uint64_t>(v.front());
            v.erase(v.begin());                 // O(n) each: O(n^2) for the whole drain
        }
        sum_shift = s;
        sink(s);
    });
    BenchResult index = bench_ns([&] {
        std::vector<int> v(n, 1);
        std::uint64_t s = 0;
        for (std::size_t head = 0; head < v.size(); ++head) {
            s += static_cast<std::uint64_t>(v[head]);   // O(1) each: nothing moves
        }
        sum_index = s;
        sink(s);
    });

    std::cout << "drain " << n << " elements, median of 11 runs (this machine)\n";
    std::cout << "  erase(begin()) each time: " << shift.median_ns / 1e6 << " ms\n";
    std::cout << "  move a head index:        " << index.median_ns / 1e6 << " ms\n";
    if (index.median_ns > 0.0) std::cout << "  shift / index: " << shift.median_ns / index.median_ns << " times\n";
    std::cout << "double n and the first number grows about four times: O(n^2) for the whole drain\n";
    return sum_shift == sum_index ? 0 : 1;      // same elements out is the only thing we assert
}
