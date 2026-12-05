// Cache, Memory and Latency in 10 Minutes: Why Data Layout Wins - slide 9: sizeof, padding and hot data
// Build: make 09_sizeof_padding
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

struct Loose {              // members in a careless order
    char   side;            // 1 byte + 7 bytes of padding
    double price;           // 8 bytes, aligned to 8
    char   flag;            // 1 byte + 3 bytes of padding
    int    qty;             // 4 bytes
};                          // sizeof(Loose) == 24
struct Tight {              // same members, largest first
    double price; int qty; char side; char flag;
};                          // sizeof(Tight) == 16: 4 per cache line
static_assert(sizeof(Tight) <= sizeof(Loose));

template <class T>
static double sum_prices(const std::vector<T>& v) {    // the hot loop: reads one field of every object
    double s = 0;
    for (const T& o : v) s += o.price;
    return s;
}

int main() {
    std::cout << "Loose: sizeof " << sizeof(Loose) << ", alignof " << alignof(Loose)
              << ", offsets: side " << offsetof(Loose, side) << ", price " << offsetof(Loose, price)
              << ", flag " << offsetof(Loose, flag) << ", qty " << offsetof(Loose, qty) << "\n";
    std::cout << "Tight: sizeof " << sizeof(Tight) << ", alignof " << alignof(Tight)
              << ", offsets: price " << offsetof(Tight, price) << ", qty " << offsetof(Tight, qty)
              << ", side " << offsetof(Tight, side) << ", flag " << offsetof(Tight, flag) << "\n";
    std::cout << "whole objects per 64 byte cache line: Loose " << 64 / sizeof(Loose) << ", Tight " << 64 / sizeof(Tight) << "\n";

    const std::size_t n = 1000000;
    std::vector<Loose> loose(n);
    std::vector<Tight> tight(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double price = static_cast<double>(i % 100);    // small whole numbers: the sums are exact
        loose[i] = Loose{'B', price, 'x', static_cast<int>(i % 10)};
        tight[i] = Tight{price, static_cast<int>(i % 10), 'B', 'x'};
    }
    double a = 0, b = 0;
    BenchResult tl = bench_ns([&] { a = sum_prices(loose); sink(static_cast<std::uint64_t>(a)); });
    BenchResult tt = bench_ns([&] { b = sum_prices(tight); sink(static_cast<std::uint64_t>(b)); });
    std::cout << "one million objects: Loose " << n * sizeof(Loose) / (1024 * 1024) << " MB, Tight "
              << n * sizeof(Tight) / (1024 * 1024) << " MB\n";
    std::cout << "sum of prices, Loose: " << a << ", " << tl.median_ns / 1e6 << " ms median (this machine)\n";
    std::cout << "sum of prices, Tight: " << b << ", " << tt.median_ns / 1e6 << " ms median (this machine)\n";
    if (tt.median_ns > 0.0) std::cout << "Loose / Tight: " << tl.median_ns / tt.median_ns << " times\n";
    return a == b ? 0 : 1;      // the only thing we assert
}
