// False Sharing in 7 Minutes: When Independent Threads Collide - slide 5: one keyword: alignas(64)
// Build: make 05_aligned_counters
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

struct Counters {                      // slide 3: a and b in one cache line
    std::atomic<std::uint64_t> a{0};
    std::atomic<std::uint64_t> b{0};
};

// Same counters, same threads: each one starts its own 64 B line.
struct Padded {
    alignas(64) std::atomic<std::uint64_t> a{0};
    alignas(64) std::atomic<std::uint64_t> b{0};
};

template <class Pair>
void hammer(Pair& p, int n) {          // slide 4: one thread per counter, no lock
    std::thread t1([&] { for (int i = 0; i < n; ++i) ++p.a; });
    std::thread t2([&] { for (int i = 0; i < n; ++i) ++p.b; });
    t1.join();
    t2.join();
}

template <class Pair>
static void describe(const char* name, const Pair& p) {
    auto pa = reinterpret_cast<std::uintptr_t>(&p.a);
    auto pb = reinterpret_cast<std::uintptr_t>(&p.b);
    std::cout << name << ": sizeof " << sizeof(Pair) << ", distance " << pb - pa << ", same 64 B line = "
              << (pa / 64 == pb / 64) << "\n";
}

int main() {
    Counters one_line;
    auto r = bench_ns([&] { hammer(one_line, 1'000'000); }, 1, 9);
    sink(one_line.a + one_line.b);

    Padded own_lines;                  // sizeof 128, distance 64
    auto r2 = bench_ns([&] { hammer(own_lines, 1'000'000); }, 1, 9);
    std::cout << "ratio = " << r.median_ns / r2.median_ns << "\n";
    sink(own_lines.a + own_lines.b);

    describe("Counters", one_line);
    describe("Padded  ", own_lines);
    std::cout << "hardware threads: " << std::thread::hardware_concurrency() << "\n";
    std::cout << "median of 9 runs, two threads, 1000000 increments each, this machine:\n";
    std::cout << "  one shared line : " << r.median_ns / 1e6 << " ms\n";
    std::cout << "  one line each   : " << r2.median_ns / 1e6 << " ms\n";
    std::cout << "a ratio near 1 means the two threads ran on one physical core (hyperthreads share L1)\n";
    std::cout << "or on a virtual machine that shares cores: repeat on real hardware\n";

    const std::uint64_t expected = 10ull * 1'000'000ull;      // 1 warm up run plus 9 timed runs
    if (one_line.a != expected || one_line.b != expected || own_lines.a != expected || own_lines.b != expected) {
        std::cout << "FAIL: the two layouts must count the same\n";
        return 1;
    }
    std::cout << "both layouts counted " << expected << " per counter: same semantics, different layout\n";
    return 0;
}
