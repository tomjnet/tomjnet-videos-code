// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 7: the one push that reallocates
// Build: make 07_push_spikes
// This one does not use bench_ns: the point is the time of EVERY push, not the time of the loop.
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

int main() {
    const std::size_t n = 1000000;
    std::cout << "median ns  max ns\n";

    std::vector<int> v;                      // no reserve
    std::vector<double> ns(n);               // one sample per push
    for (std::size_t i = 0; i < n; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        v.push_back(static_cast<int>(i));    // most pushes: one store
        auto t1 = std::chrono::steady_clock::now();
        ns[i] = std::chrono::duration<double, std::nano>(t1 - t0).count();
    }
    std::sort(ns.begin(), ns.end());
    // median: the cheap push. max: the push that reallocated
    std::cout << ns[n / 2] << " ns  " << ns[n - 1] << " ns\n";

    const double median = ns[n / 2];
    const double p99 = ns[n * 99 / 100];
    const double p9999 = ns[n / 10000 * 9999];
    const double worst = ns[n - 1];
    double total = 0.0;
    for (double x : ns) total += x;

    std::cout << "\n" << n << " calls of push_back without reserve (this machine):\n";
    std::cout << "  mean    " << total / static_cast<double>(n) << " ns   the amortized story: looks fine\n";
    std::cout << "  median  " << median << " ns   the cheap push, mostly the cost of reading the clock twice\n";
    std::cout << "  p99     " << p99 << " ns\n";
    std::cout << "  p99.99  " << p9999 << " ns\n";
    std::cout << "  max     " << worst << " ns   the push that reallocated: allocate, move every element, free\n";
    if (median > 0.0) std::cout << "  max / median: " << worst / median << " times\n";
    else std::cout << "  the clock of this system ticks slower than one push, so the median reads 0\n";
    std::cout << "the mean hides it; one event in the tail paid for the growth of the whole vector\n";
    return v.size() == n ? 0 : 1;            // timings are printed, never asserted
}
