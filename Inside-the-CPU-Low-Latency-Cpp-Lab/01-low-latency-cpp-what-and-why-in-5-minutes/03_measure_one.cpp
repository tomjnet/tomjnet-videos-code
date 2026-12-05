// Low Latency C++ in 5 Minutes: What It Is and Why It Matters - slide 3: throughput versus latency
// Build: make 03_measure_one
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

struct Order { std::uint32_t id; std::uint32_t qty; };

static volatile std::uint64_t g_book = 0;

// The work we care about. One order in 200 walks a longer path, the way a real
// system sometimes allocates, misses the cache or takes a rare branch: that is the tail.
static void handle(const Order& o) {
    std::uint64_t acc = o.qty;
    const int rounds = (o.id % 200 == 0) ? 20000 : 200;
    for (int i = 0; i < rounds; ++i) acc = acc * 6364136223846793005ULL + 1442695040888963407ULL;
    g_book = g_book + acc;
}

int main() {
    std::mt19937 rng(42);
    std::vector<long long> samples;
    const std::size_t requests = 10000;
    samples.reserve(requests);                 // no allocation inside the timed loop

    auto start = std::chrono::steady_clock::now();
    for (std::size_t i = 0; i < requests; ++i) {
        Order order{static_cast<std::uint32_t>(i + 1), static_cast<std::uint32_t>(rng() % 100 + 1)};

        // latency: how long ONE request waits, in nanoseconds
        auto t0 = std::chrono::steady_clock::now();
        handle(order);                         // the work we care about
        auto t1 = std::chrono::steady_clock::now();
        auto ns = std::chrono::duration_cast<
            std::chrono::nanoseconds>(t1 - t0).count();
        samples.push_back(ns);                 // keep every sample
    }
    auto stop = std::chrono::steady_clock::now();

    // throughput: requests per second, an average
    // latency: sort the samples, read the median and the p99
    double seconds = std::chrono::duration<double>(stop - start).count();
    long long total = 0;
    for (long long s : samples) total += s;
    std::sort(samples.begin(), samples.end());

    std::cout << "requests:    " << samples.size() << "\n";
    std::cout << "throughput:  " << static_cast<long long>(static_cast<double>(requests) / seconds)
              << " requests per second (this machine)\n";
    std::cout << "average:     " << total / static_cast<long long>(samples.size()) << " ns\n";
    std::cout << "median:      " << samples[samples.size() / 2] << " ns\n";
    std::cout << "p99:         " << samples[samples.size() * 99 / 100] << " ns\n";
    std::cout << "p99.9:       " << samples[samples.size() * 999 / 1000] << " ns\n";
    std::cout << "max:         " << samples.back() << " ns\n";
    std::cout << "the average sits between the median and the tail and describes neither\n";
    return 0;
}
