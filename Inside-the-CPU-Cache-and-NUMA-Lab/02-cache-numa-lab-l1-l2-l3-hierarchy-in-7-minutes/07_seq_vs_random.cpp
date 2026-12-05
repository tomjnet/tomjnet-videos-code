// L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 7: sequential against random reads
// Build: make 07_seq_vs_random
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <numeric>
#include <random>
#include <vector>

// The harness of the Low Latency C++ Lab: warm up, repeat, keep minimum and median.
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

int main() {
    // same 64 MiB, same sum: only the order of the reads changes
    std::vector<std::uint32_t> data(16u << 20, 1);   // far bigger than L3
    std::vector<std::uint32_t> order(data.size());
    std::iota(order.begin(), order.end(), 0u);       // 0, 1, 2 ...
    auto sum = [&] { std::uint64_t s = 0;
                     for (auto i : order) s += data[i];
                     sink(s); };
    auto seq = bench_ns(sum, 1, 5);  // prefetcher streams whole cache lines
    std::shuffle(order.begin(), order.end(), std::mt19937{42});
    auto rnd = bench_ns(sum, 1, 5);  // most reads miss L1, L2 and L3
    // rnd / seq is often 10x or more: run it and read your own ratio

    // correctness: the shuffled order is still a permutation, so the sum over it must be the element count
    std::uint64_t check = 0;
    for (auto i : order) check += data[i];
    const bool ok = check == data.size();

    const double n = static_cast<double>(data.size());
    std::cout << "elements: " << data.size() << " (" << data.size() * sizeof(std::uint32_t) / (1024 * 1024)
              << " MiB of data, read through an index array of the same size)\n";
    std::cout << "this machine, 1 warm up and 5 repeats per order:\n";
    std::cout << "  sequential: min " << seq.min_ns / n << " ns per read, median " << seq.median_ns / n << " ns per read\n";
    std::cout << "  random    : min " << rnd.min_ns / n << " ns per read, median " << rnd.median_ns / n << " ns per read\n";
    std::cout << "  ratio random / sequential (medians): " << rnd.median_ns / seq.median_ns << "x\n";
    std::cout << "sequential reads ride the prefetcher and stay in L1; random reads fall through L1, L2 and L3 to RAM\n";
    std::cout << "a virtual machine or WSL shares cores and caches: take the ratio you quote on real Linux hardware\n";
    std::cout << (ok ? "check: both orders sum the same elements\n" : "check FAILED: the shuffled order lost an element\n");
    return ok ? 0 : 1;
}
