// Branch Prediction in 10 Minutes: Why Some if Statements Are Expensive - slide 8: going branchless
// Build: make 08_branchless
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

using Values = std::vector<std::uint64_t>;

static std::uint64_t sum_branch(const Values& v) {
    std::uint64_t sum = 0;
    for (std::uint64_t x : v) {
        // with a branch: one side runs, the CPU must guess which one
        if (x >= 128) sum += x;
    }
    return sum;
}

static std::uint64_t sum_mask(const Values& v) {
    std::uint64_t sum = 0;
    for (std::uint64_t x : v) {
        // branchless 1: a mask, all ones or all zeros, no jump
        std::uint64_t mask = 0 - std::uint64_t(x >= 128);
        sum += mask & x;
    }
    return sum;
}

static std::uint64_t sum_ternary(const Values& v) {
    std::uint64_t sum = 0;
    for (std::uint64_t x : v) {
        // branchless 2: a ternary this simple usually becomes cmov
        sum += (x >= 128) ? x : 0;
    }
    return sum;
}
// nothing to mispredict, but both sides are always computed:
// a well predicted branch is cheaper than that

static void report(const char* name, const Values& sorted, const Values& shuffled, std::uint64_t (*f)(const Values&)) {
    auto a = bench_ns([&] { sink(f(sorted)); });
    auto b = bench_ns([&] { sink(f(shuffled)); });
    std::cout << name << " sorted " << a.median_ns / 1e6 << " ms, shuffled " << b.median_ns / 1e6
              << " ms (median, this machine)\n";
}

int main() {
    const std::size_t n = 1000000;
    std::mt19937 rng(12345);                                  // fixed seed: the same work on every run
    Values shuffled(n);
    for (std::uint64_t& x : shuffled) x = rng() & 255u;
    Values sorted = shuffled;
    std::sort(sorted.begin(), sorted.end());

    const std::uint64_t s1 = sum_branch(shuffled), s2 = sum_mask(shuffled), s3 = sum_ternary(shuffled);
    std::cout << "sums: if " << s1 << ", mask " << s2 << ", ternary " << s3 << "\n";
    report("if:     ", sorted, shuffled, sum_branch);
    report("mask:   ", sorted, shuffled, sum_mask);
    report("ternary:", sorted, shuffled, sum_ternary);
    std::cout << "branchless rows should not care about the order. if the if row does not care either,\n"
                 "the optimizer already made it branchless: check with g++ -O2 -S -masm=intel\n";
    return (s1 == s2 && s2 == s3) ? 0 : 1;                    // same sum is the only thing we assert
}
