// Branch Prediction in 10 Minutes: Why Some if Statements Are Expensive - slide 5: the experiment: sorted versus shuffled
// Build: make 05_sorted_vs_shuffled
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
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

static std::vector<int> random_bytes(std::size_t n) {
    std::mt19937 rng(12345);                                  // fixed seed: the same work on every run
    std::vector<int> v(n);
    for (int& x : v) x = static_cast<int>(rng() & 255u);
    return v;
}

int main() {
    const std::size_t n = 1000000;

    // same values, same loop, same Big-O: only the order differs
    std::vector<int> shuffled = random_bytes(n);   // 0 to 255
    std::vector<int> sorted = shuffled;
    std::sort(sorted.begin(), sorted.end());
    auto sum_big = [](const std::vector<int>& v) {
        std::uint64_t sum = 0;
        for (int x : v)
            if (x >= 128) sum += x;                // one branch per element
        return sum;                                // O(n) either way
    };
    auto a = bench_ns([&] { sink(sum_big(sorted)); });
    auto b = bench_ns([&] { sink(sum_big(shuffled)); });

    const std::uint64_t sum_sorted = sum_big(sorted), sum_shuffled = sum_big(shuffled);
    std::cout << "elements: " << n << ", sum sorted: " << sum_sorted << ", sum shuffled: " << sum_shuffled << "\n";
    std::cout << "sorted:   median " << a.median_ns / 1e6 << " ms, min " << a.min_ns / 1e6 << " ms (this machine)\n";
    std::cout << "shuffled: median " << b.median_ns / 1e6 << " ms, min " << b.min_ns / 1e6 << " ms (this machine)\n";
    if (a.median_ns > 0.0) std::cout << "shuffled / sorted: " << b.median_ns / a.median_ns << " times\n";
    std::cout << "a ratio close to 1 means the optimizer turned the if into cmov or SIMD: no branch,\n"
                 "nothing to mispredict. 07_real_branch keeps a branch the compiler cannot remove.\n";
    return sum_sorted == sum_shuffled ? 0 : 1;                // same sum is the only thing we assert
}
