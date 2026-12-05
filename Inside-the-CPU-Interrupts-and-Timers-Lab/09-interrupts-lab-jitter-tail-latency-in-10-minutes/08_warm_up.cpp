// Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 8: warm up, and keep the outliers
// Build: make 08_warm_up
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>

#if defined(__linux__)
constexpr int samples = 2000;                // 2 seconds at one wakeup per millisecond
#else
constexpr int samples = 100;                 // coarse sleep timers: a wakeup can take 15 ms here
#endif

static std::vector<std::uint64_t> all_us;    // every wakeup, the warm up included, to compare later

// one cycle of the loop of slide 7: sleep until the next absolute deadline, return how late we woke up
static std::uint64_t one_wakeup() {
    static auto next = std::chrono::steady_clock::now();
    next += std::chrono::microseconds(1000);
    std::this_thread::sleep_until(next);
    auto late = std::chrono::steady_clock::now() - next;
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(late).count();
    std::uint64_t result = us < 0 ? 0 : static_cast<std::uint64_t>(us);
    all_us.push_back(result);
    return result;
}

int main() {
    std::vector<std::uint64_t> lat_us;
    all_us.reserve(4096);

    // first iterations pay page faults, cold caches, a sleepy core
    constexpr int warm_up = 200;                 // measured, then dropped
    lat_us.reserve(samples);                     // no allocation in loop
    for (int i = 0; i < warm_up + samples; ++i) {
        std::uint64_t us = one_wakeup();         // same code path
        if (i >= warm_up) lat_us.push_back(us);  // keep steady state
    }
    // outliers are the result: never delete them, explain them
    auto worst = *std::max_element(lat_us.begin(), lat_us.end());

    auto first = all_us.begin();
    auto split = first + warm_up;
    std::cout << "this machine, wakeup latency in us\n";
    std::cout << "  very first wakeup        : " << all_us.front() << "\n";
    std::cout << "  worst of the warm up     : " << *std::max_element(first, split) << "  (" << warm_up
              << " wakeups, dropped)\n";
    std::cout << "  worst of the steady state: " << worst << "  (" << lat_us.size() << " wakeups, kept)\n";
    std::cout << "the steady state maximum stays in the report: it is the finding, not an error\n";

    bool ok = lat_us.size() == static_cast<std::size_t>(samples)
              && all_us.size() == static_cast<std::size_t>(warm_up + samples);
    std::cout << (ok ? "check: PASS (the warm up ran the same path and was not recorded)\n" : "check: FAIL\n");
    return ok ? 0 : 1;
}
