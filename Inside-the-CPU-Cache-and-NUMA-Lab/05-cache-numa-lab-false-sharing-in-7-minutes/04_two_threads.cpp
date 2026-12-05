// False Sharing in 7 Minutes: When Independent Threads Collide - slide 4: two threads, two counters, no lock
// Build: make 04_two_threads
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <thread>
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

struct Counters {
    std::atomic<std::uint64_t> a{0};   // only thread 1 writes a
    std::atomic<std::uint64_t> b{0};   // only thread 2 writes b
};

// Each thread increments its own counter: no shared data, no lock.
template <class Pair>
void hammer(Pair& p, int n) {
    std::thread t1([&] { for (int i = 0; i < n; ++i) ++p.a; });
    std::thread t2([&] { for (int i = 0; i < n; ++i) ++p.b; });
    t1.join();
    t2.join();
}

int main() {
    std::cout << "hardware threads: " << std::thread::hardware_concurrency() << "\n";

    Counters one_line;                 // a and b share one cache line
    auto r = bench_ns([&] { hammer(one_line, 1'000'000); }, 1, 9);
    sink(one_line.a + one_line.b);     // every ++ steals the line back

    const std::uint64_t expected = 10ull * 1'000'000ull;      // 1 warm up run plus 9 timed runs
    std::cout << "a = " << one_line.a << ", b = " << one_line.b << " (expected " << expected << " each)\n";
    std::cout << "two threads, 1000000 increments each, counters 8 bytes apart, this machine:\n";
    std::cout << "  min    " << r.min_ns / 1e6 << " ms\n";
    std::cout << "  median " << r.median_ns / 1e6 << " ms, about " << r.median_ns / 1e6 << " ns per increment\n";
    std::cout << "the result is correct: false sharing costs time, never correctness\n";
    std::cout << "run 05_aligned_counters for the same loop with one cache line per counter\n";

    if (one_line.a != expected || one_line.b != expected) {
        std::cout << "FAIL: a counter lost an increment\n";
        return 1;
    }
    return 0;
}
