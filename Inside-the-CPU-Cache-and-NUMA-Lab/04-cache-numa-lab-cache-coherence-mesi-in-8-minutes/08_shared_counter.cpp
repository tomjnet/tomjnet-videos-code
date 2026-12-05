// Cache Coherence and MESI in 8 Minutes: How Cores Share Data - slide 8: two threads, one shared counter
// Build: make 08_shared_counter
// Timings are from this machine and this run. Take them on real Linux hardware: a virtual machine may put
// both threads on one core, and then there is no second cache to fight with.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iomanip>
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

static constexpr int kIters = 2000000;      // adds per thread, per run
static constexpr int kRuns = 1 + 5;         // bench_ns below: 1 warm up plus 5 timed runs

int main() {
    std::cout << "logical CPUs: " << std::thread::hardware_concurrency() << "\n";

    std::atomic<std::uint64_t> shared{0};   // one line, two writers
    auto work = [&] {
        for (int i = 0; i < kIters; ++i)
            shared.fetch_add(1, std::memory_order_relaxed);
    };                                      // each add needs the line in M
    auto t = bench_ns([&] {
        std::thread a(work), b(work);       // the line bounces: ping pong
        a.join(); b.join();
    }, 1, 5);
    sink(shared.load());                    // exact total, no lock anywhere

    // the same number of adds from one thread: the line goes to Modified once and stays in that core
    std::atomic<std::uint64_t> alone{0};
    auto solo_work = [&] {
        for (int i = 0; i < 2 * kIters; ++i)
            alone.fetch_add(1, std::memory_order_relaxed);
    };
    auto solo = bench_ns([&] {
        std::thread a(solo_work);
        a.join();
    }, 1, 5);
    sink(alone.load());

    const std::uint64_t expected = static_cast<std::uint64_t>(kRuns) * 2u * static_cast<std::uint64_t>(kIters);
    const double adds = 2.0 * kIters;
    std::cout << std::fixed << std::setprecision(2)
              << "two threads, one counter: median " << t.median_ns / 1e6 << " ms, min " << t.min_ns / 1e6
              << " ms, " << t.median_ns / adds << " ns per add (this machine)\n"
              << "one thread, same adds   : median " << solo.median_ns / 1e6 << " ms, min " << solo.min_ns / 1e6
              << " ms, " << solo.median_ns / adds << " ns per add (this machine)\n"
              << "two threads against one : " << t.median_ns / solo.median_ns
              << " times the time (this machine); below 1 would be a speed up\n"
              << "every add needs the line in Modified, so the two cores take turns\n"
              << "total " << shared.load() << ", expected " << expected
              << ": std::atomic keeps it exact, with no lock\n";
    return (shared.load() == expected && alone.load() == expected) ? 0 : 1;
}
