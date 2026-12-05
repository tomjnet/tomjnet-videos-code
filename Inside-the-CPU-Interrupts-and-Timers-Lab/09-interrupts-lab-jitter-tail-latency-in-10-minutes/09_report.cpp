// Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 9: the report: an ascii histogram
// Build: make 09_report
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__)
constexpr int kSamples = 3000;               // 3 seconds at one wakeup per millisecond
#else
constexpr int kSamples = 100;                // coarse sleep timers: a wakeup can take 15 ms here
#endif
constexpr int kWarmUp = 200;

static std::array<std::uint64_t, 16> buckets{};

static void record(std::uint64_t us) {       // slide 5: bucket b holds [2^b, 2^(b+1)) microseconds
    std::size_t b = 0;
    while (us > 1 && b + 1 < buckets.size()) {
        us >>= 1;
        ++b;
    }
    ++buckets[b];
}

static std::uint64_t one_wakeup() {          // slide 7: how late did the wakeup come
    static auto next = std::chrono::steady_clock::now();
    next += std::chrono::microseconds(1000);
    std::this_thread::sleep_until(next);
    auto late = std::chrono::steady_clock::now() - next;
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(late).count();
    return us < 0 ? 0 : static_cast<std::uint64_t>(us);
}

static std::uint64_t percentile(const std::vector<std::uint64_t>& sorted, double p) {   // slide 4
    auto n = static_cast<double>(sorted.size());
    auto rank = static_cast<std::size_t>(std::ceil(p / 100.0 * n));
    return sorted[rank == 0 ? 0 : rank - 1];
}

int main() {
    std::vector<std::uint64_t> lat_us;
    lat_us.reserve(static_cast<std::size_t>(kSamples));
    for (int i = 0; i < kWarmUp + kSamples; ++i) {   // slide 8: warm up first, then record
        std::uint64_t us = one_wakeup();
        if (i >= kWarmUp) {
            lat_us.push_back(us);
            record(us);
        }
    }
    std::sort(lat_us.begin(), lat_us.end());
    std::uint64_t p50 = percentile(lat_us, 50.0);
    std::uint64_t p99 = percentile(lat_us, 99.0);
    std::uint64_t p999 = percentile(lat_us, 99.9);
    std::uint64_t worst = lat_us.back();

    std::cout << "wakeup latency, " << lat_us.size() << " samples after " << kWarmUp
              << " warm up wakeups (this machine)\n";
    // one row per bucket, bar length on a log scale so 1 hit shows
    for (std::size_t b = 0; b < buckets.size(); ++b) {
        if (buckets[b] == 0) continue;
        auto hits = static_cast<double>(buckets[b]);
        auto len = static_cast<std::size_t>(1.0 + 4.0 * std::log10(hits));
        std::cout << std::setw(6) << (1u << b) << " us |"
                  << std::string(len, '#') << ' ' << buckets[b] << '\n';
    }
    std::cout << "p50 " << p50 << "  p99 " << p99 << "  p99.9 " << p999
              << "  max " << worst << " us\n";

    std::cout << "with " << lat_us.size() << " samples p99.9 rests on very few points:"
                 " a real run takes 100000 or more\n";
    return 0;
}
