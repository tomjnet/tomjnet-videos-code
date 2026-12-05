// Jitter and Tail Latency: A Measurement Lab in 10 Minutes - slide 7: a wakeup latency loop like cyclictest
// Build: make 07_wakeup_loop
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <thread>
#include <vector>

#if defined(__linux__)
constexpr int kSamples = 2000;               // 2 seconds at one wakeup per millisecond
#else
constexpr int kSamples = 150;                // coarse sleep timers: a wakeup can take 15 ms here
#endif

template <class D>
static std::uint64_t to_us(D d) {            // a duration as whole microseconds, never negative
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(d).count();
    return us < 0 ? 0 : static_cast<std::uint64_t>(us);
}

int main() {
    const int samples = kSamples;
    const auto interval = std::chrono::microseconds(1000);
    std::vector<std::uint64_t> lat_us;
    lat_us.reserve(static_cast<std::size_t>(samples));

    // like cyclictest: ask for a wakeup, measure how late it came
    auto next = std::chrono::steady_clock::now();
    for (int i = 0; i < samples; ++i) {
        next += interval;                        // absolute deadline
        std::this_thread::sleep_until(next);     // timer IRQ + scheduler
        auto late = std::chrono::steady_clock::now() - next;
        lat_us.push_back(to_us(late));           // wakeup latency
    }

    std::sort(lat_us.begin(), lat_us.end());
    std::cout << samples << " wakeups, one per 1000 us, latency = wakeup - deadline (this machine)\n";
    std::cout << "  min    " << lat_us.front() << " us\n";
    std::cout << "  median " << lat_us[lat_us.size() / 2] << " us\n";
    std::cout << "  max    " << lat_us.back() << " us\n";
    std::cout << "  jitter " << lat_us.back() - lat_us.front() << " us (max - min)\n";
#if defined(__linux__)
    std::cout << "no warm up and no percentiles yet: the next samples add them\n";
#else
    std::cout << "not Linux: the sleep timer here can be as coarse as 15.6 ms, so the same loop\n"
                 "shows a very different distribution; take the real numbers on Linux hardware\n";
#endif
    return 0;
}
