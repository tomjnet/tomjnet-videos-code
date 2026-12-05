// Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 5: histograms with log buckets
// Build: make 05_log_histogram
#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>

// log2 buckets: bucket b holds [2^b, 2^(b+1)) microseconds
// 16 counters cover 1 us to 65 ms, the tail stays visible
std::array<std::uint64_t, 16> buckets{};

void record(std::uint64_t us) {              // O(1), no allocation
    std::size_t b = 0;
    while (us > 1 && b + 1 < buckets.size()) {
        us >>= 1;                            // floor(log2(us))
        ++b;
    }
    ++buckets[b];                            // one cache line touched
}

int main() {
    // a model of a wakeup latency run, fixed seed: a body at 3 to 8 us, a periodic disturbance
    // every 97 samples (hundreds of us) and a rare one every 10007 samples (milliseconds)
    std::mt19937 rng(9);
    const std::uint64_t n = 100000;
    for (std::uint64_t i = 1; i <= n; ++i) {
        std::uint64_t us = 3 + rng() % 6;
        if (i % 97 == 0) us += 100 + rng() % 400;
        if (i % 10007 == 0) us += 5000 + rng() % 20000;
        record(us);
    }

    std::cout << n << " modelled samples in " << buckets.size() << " counters ("
              << sizeof(buckets) << " bytes, " << (sizeof(buckets) + 63) / 64 << " cache lines)\n\n";
    std::uint64_t total = 0;
    for (std::size_t b = 0; b < buckets.size(); ++b) {
        total += buckets[b];
        if (buckets[b] == 0) continue;
        std::cout << "  bucket " << std::setw(2) << b << "  [" << std::setw(5) << (1u << b) << ", "
                  << std::setw(5) << (2u << b) << ") us  " << std::setw(6) << buckets[b] << " samples\n";
    }
    std::cout << "\nlinear 1 us buckets would need 65536 counters for the same range\n";

    // edge cases: 0 and 1 land in bucket 0, anything past the range is clamped into the last bucket
    std::array<std::uint64_t, 16> before = buckets;
    record(0);
    record(1);
    record(std::uint64_t{1} << 40);
    bool ok = total == n && buckets[0] == before[0] + 2 && buckets[15] == before[15] + 1;
    std::cout << (ok ? "check: PASS (every sample counted once, out of range values clamped)\n" : "check: FAIL\n");
    return ok ? 0 : 1;
}
