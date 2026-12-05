// My First C++ Performance Benchmark: Measure Before You Optimize - slide 5: sink: keep the result alive
// Build: make 05_sink
// The slide puts the sink comment on its own line; this is the shared harness block of the series, unchanged.
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

static std::vector<std::uint32_t> make_data(std::size_t n) {
    std::mt19937 rng(42);
    std::vector<std::uint32_t> v(n);
    for (auto& x : v) x = static_cast<std::uint32_t>(rng() % 1000);
    return v;
}

template <class T>
static long long ns_between(T a, T b) {
    return static_cast<long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count());
}

static long long timed_sum(const std::vector<std::uint32_t>& data) {
    auto t0 = std::chrono::steady_clock::now();
    std::uint64_t sum = 0;
    for (auto x : data) sum += x;
    sink(sum);
    auto t1 = std::chrono::steady_clock::now();
    return ns_between(t0, t1);
}

int main() {
    std::vector<std::uint32_t> data = make_data(1'000'000);

    auto t0 = std::chrono::steady_clock::now();
    std::uint64_t sum = 0;
    for (auto x : data) sum += x;          // O(n): now it must run
    sink(sum);                  // volatile write: observable effect
    auto t1 = std::chrono::steady_clock::now();
    std::cout << ns_between(t0, t1) << " ns\n";
    // one store per call: sink once after the loop, never inside

    std::cout << "^ one million elements, sum = " << sum << " (this machine)\n";

    // a real measurement grows with the work: ten times the data, about ten times the time
    std::vector<std::uint32_t> big = make_data(10'000'000);
    long long small_ns = timed_sum(data);
    long long big_ns = timed_sum(big);
    std::cout << " 1 000 000 elements: " << small_ns << " ns (this machine)\n";
    std::cout << "10 000 000 elements: " << big_ns << " ns (this machine)\n";
    if (small_ns > 0)
        std::cout << "ratio: " << static_cast<double>(big_ns) / static_cast<double>(small_ns)
                  << " (the deleted loop of slide 4 stays near zero for any n)\n";
    std::cout << "g_sink = " << g_sink << "\n";
    return 0;
}
