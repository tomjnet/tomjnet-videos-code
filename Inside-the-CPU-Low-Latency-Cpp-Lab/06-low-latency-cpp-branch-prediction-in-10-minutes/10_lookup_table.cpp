// Branch Prediction in 10 Minutes: Why Some if Statements Are Expensive - slide 10: a lookup table instead of a chain of ifs
// Build: make 10_lookup_table
#include <algorithm>
#include <array>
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

static constexpr std::array<int, 256> make_costs() {
    std::array<int, 256> t{};                                 // every other message type costs 0
    t['A'] = 3; t['C'] = 1; t['M'] = 2; t['T'] = 5;
    return t;
}
static constexpr std::array<int, 256> kCost = make_costs();   // 1 KB: a few cache lines, always hot

// a chain of ifs: up to four branches per message
int cost_if(char t) {
    if (t == 'A') return 3;            // add
    if (t == 'C') return 1;            // cancel
    if (t == 'M') return 2;            // modify
    if (t == 'T') return 5;            // trade
    return 0;
}
// a table of 256 entries: one load, no branch, O(1)
int cost_lut(char t) {
    return kCost[static_cast<unsigned char>(t)];
}

int main() {
    const std::size_t n = 1000000;
    const char types[] = {'A', 'C', 'M', 'T', 'X'};
    std::mt19937 rng(12345);                                  // fixed seed: the same work on every run
    std::vector<char> msgs(n);
    for (char& m : msgs) m = types[rng() % 5u];               // random order: every if in the chain is a guess

    auto total_if = [&] {
        std::uint64_t s = 0;
        for (char m : msgs) s += static_cast<std::uint64_t>(cost_if(m));
        return s;
    };
    auto total_lut = [&] {
        std::uint64_t s = 0;
        for (char m : msgs) s += static_cast<std::uint64_t>(cost_lut(m));
        return s;
    };

    const std::uint64_t s1 = total_if(), s2 = total_lut();
    auto a = bench_ns([&] { sink(total_if()); });
    auto b = bench_ns([&] { sink(total_lut()); });
    std::cout << "messages: " << n << ", total cost: if chain " << s1 << ", table " << s2 << "\n";
    std::cout << "chain of ifs: median " << a.median_ns / 1e6 << " ms (this machine)\n";
    std::cout << "lookup table: median " << b.median_ns / 1e6 << " ms (this machine)\n";
    if (b.median_ns > 0.0) std::cout << "if chain / table: " << a.median_ns / b.median_ns << " times\n";
    std::cout << "a ratio close to 1 means the compiler already replaced the chain: read its output first\n";
    return s1 == s2 ? 0 : 1;                                  // same total is the only thing we assert
}
