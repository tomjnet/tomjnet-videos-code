// Branch Prediction in 10 Minutes: Why Some if Statements Are Expensive - slide 7: the honest version: keep a real branch
// Build: make 07_real_branch
// Run with no argument for both orders, or with "sorted" or "shuffled" for one (11_perf_branch_misses.sh).
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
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

static std::vector<int> random_bytes(std::size_t n) {
    std::mt19937 rng(12345);                                  // fixed seed: the same work on every run
    std::vector<int> v(n);
    for (int& x : v) x = static_cast<int>(rng() & 255u);
    return v;
}

int main(int argc, char** argv) {
    const std::size_t n = 1000000;
    const std::string only = argc > 1 ? argv[1] : "";

    std::vector<int> shuffled = random_bytes(n);
    std::vector<int> sorted = shuffled;
    std::sort(sorted.begin(), sorted.end());
    std::vector<int> big;
    big.reserve(n);

    // at -O2 the compiler may turn `if (x >= 128) sum += x` into
    // cmov or SIMD: no branch left, no difference left to measure.
    // Keep a real branch: the taken side does work it cannot fold.
    auto keep_big = [](const std::vector<int>& v,
                       std::vector<int>& out) {
        out.clear();                         // capacity stays: no malloc
        for (int x : v)
            if (x >= 128) out.push_back(x);  // cmp plus jump, for real
        return out.size();                   // O(n), one branch each
    };
    // sorted: two long runs, predictable   shuffled: a coin flip

    const std::size_t kept_sorted = keep_big(sorted, big);
    const std::size_t kept_shuffled = keep_big(shuffled, big);
    std::cout << "elements: " << n << ", kept (x >= 128): " << kept_sorted << " sorted, " << kept_shuffled << " shuffled\n";

    BenchResult a{0.0, 0.0}, b{0.0, 0.0};
    if (only != "shuffled") {
        a = bench_ns([&] { sink(keep_big(sorted, big)); });
        std::cout << "sorted:   median " << a.median_ns / 1e6 << " ms, min " << a.min_ns / 1e6 << " ms (this machine)\n";
    }
    if (only != "sorted") {
        b = bench_ns([&] { sink(keep_big(shuffled, big)); });
        std::cout << "shuffled: median " << b.median_ns / 1e6 << " ms, min " << b.min_ns / 1e6 << " ms (this machine)\n";
    }
    if (a.median_ns > 0.0 && b.median_ns > 0.0)
        std::cout << "shuffled / sorted: " << b.median_ns / a.median_ns << " times: same values, same code, only the order differs\n";
    return kept_sorted == kept_shuffled ? 0 : 1;              // same count is the only thing we assert
}
