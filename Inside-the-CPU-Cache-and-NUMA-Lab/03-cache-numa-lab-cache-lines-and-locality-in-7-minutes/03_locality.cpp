// Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 3: spatial and temporal locality
// Build: make 03_locality
#include <chrono>
#include <cstddef>
#include <iostream>
#include <numeric>
#include <random>
#include <utility>
#include <vector>

static double ns_since(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count();
}

int main() {
    const std::size_t n = std::size_t{1} << 22;          // 4M elements: 16 MiB of int, far beyond L1 and L2
    std::vector<int> v(n, 1);
    std::vector<int> hot(1024, 0);                        // 4 KiB: 64 cache lines

    // one cycle through all n slots in random order (Sattolo shuffle, fixed seed): the pointer chase
    std::vector<std::size_t> next(n);
    std::iota(next.begin(), next.end(), std::size_t{0});
    std::mt19937 rng(12345);
    for (std::size_t i = n - 1; i > 0; --i) std::swap(next[i], next[rng() % i]);
    std::size_t p = 0;

    auto t0 = std::chrono::steady_clock::now();
    // spatial locality: neighbours share a line, 16 ints per 64 bytes
    long long sum = 0;
    for (std::size_t i = 0; i < v.size(); ++i)
        sum += v[i];                  // 1 cache line per 16 elements
    const double spatial_ns = ns_since(t0) / static_cast<double>(n);

    t0 = std::chrono::steady_clock::now();
    // temporal locality: the same few lines again and again
    for (int pass = 0; pass < 100; ++pass)
        for (std::size_t i = 0; i < 1024; ++i)
            hot[i] += 1;              // 4 KiB stays in L1: 64 lines
    const double temporal_ns = ns_since(t0) / (100.0 * 1024.0);

    t0 = std::chrono::steady_clock::now();
    // neither: every hop lands on a line nobody touched before
    for (std::size_t i = 0; i < n; ++i) p = next[p];  // 1 miss per hop
    const double chase_ns = ns_since(t0) / static_cast<double>(n);

    std::cout << "spatial  (sum of 4M ints, in order):      sum " << sum << ", "
              << spatial_ns << " ns per element, this machine\n";
    std::cout << "temporal (100 passes over 4 KiB):         hot[0] " << hot[0] << ", "
              << temporal_ns << " ns per element, this machine\n";
    std::cout << "neither  (4M hops through 32 MiB):        ends at " << p << ", "
              << chase_ns << " ns per hop, this machine\n";
    std::cout << "chase against sum: " << chase_ns / spatial_ns << "x per element, this machine\n";
    std::cout << "the compiler may vectorize the first two loops; the chase cannot start hop k+1 before hop k ends\n";

    // correctness: the cycle visits every slot once, so n hops from 0 come back to 0
    if (sum != static_cast<long long>(n) || hot[0] != 100 || p != 0) {
        std::cout << "FAILED: a loop did not do the work the slide describes\n";
        return 1;
    }
    return 0;
}
