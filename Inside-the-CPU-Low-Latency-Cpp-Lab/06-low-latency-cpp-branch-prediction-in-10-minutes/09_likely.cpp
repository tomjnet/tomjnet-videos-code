// Branch Prediction in 10 Minutes: Why Some if Statements Are Expensive - slide 9: [[likely]] and [[unlikely]]: hints, not magic
// Build: make 09_likely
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

struct Order { std::uint32_t qty; std::uint32_t price; };

static std::uint64_t g_sent = 0, g_rejected = 0, g_notional = 0;
static bool risk_check_fails(const Order& o) { return o.qty > 9990u; }         // about one order in a thousand
static void reject(const Order& o) { ++g_rejected; g_notional ^= o.price; }
static void send(const Order& o) { ++g_sent; g_notional += std::uint64_t(o.qty) * o.price; }

static void run_hinted(const std::vector<Order>& orders) {
    // [[likely]] and [[unlikely]]: a hint about code layout (C++20)
    for (const Order& o : orders) {
        if (risk_check_fails(o)) [[unlikely]] {
            reject(o);                     // cold path: moved away
            continue;
        }
        send(o);                           // hot path: falls through,
    }                                      // stays in the cache
    // it does not train the predictor and cannot fix a coin flip
    // a wrong hint makes it slower: measure before and after
}

static void run_plain(const std::vector<Order>& orders) {
    for (const Order& o : orders) {
        if (risk_check_fails(o)) {
            reject(o);
            continue;
        }
        send(o);
    }
}

int main() {
    const std::size_t n = 1000000;
    std::mt19937 rng(12345);                                  // fixed seed: the same work on every run
    std::vector<Order> orders(n);
    for (Order& o : orders) {
        o.qty = static_cast<std::uint32_t>(rng() % 10000u + 1u);
        o.price = static_cast<std::uint32_t>(rng() % 500u + 1u);
    }

    g_sent = g_rejected = g_notional = 0;
    run_plain(orders);
    const std::uint64_t sent = g_sent, rejected = g_rejected, notional = g_notional;
    g_sent = g_rejected = g_notional = 0;
    run_hinted(orders);
    const bool same = sent == g_sent && rejected == g_rejected && notional == g_notional;

    auto a = bench_ns([&] { run_plain(orders); sink(g_notional); });
    auto b = bench_ns([&] { run_hinted(orders); sink(g_notional); });
    std::cout << "orders: " << n << ", sent: " << sent << ", rejected: " << rejected << "\n";
    std::cout << "plain if:          median " << a.median_ns / 1e6 << " ms (this machine)\n";
    std::cout << "with [[unlikely]]: median " << b.median_ns / 1e6 << " ms (this machine)\n";
    std::cout << "expect a small difference or none: the branch was already well predicted,\n"
                 "the attribute only moves the cold code out of the hot path\n";
    return same ? 0 : 1;                                      // same result is the only thing we assert
}
