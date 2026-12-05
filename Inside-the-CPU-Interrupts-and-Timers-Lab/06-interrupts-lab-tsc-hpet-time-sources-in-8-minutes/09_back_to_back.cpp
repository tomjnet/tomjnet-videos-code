// TSC, HPET and Hardware Time Sources in 8 Minutes - slide 9: back to back timestamps: the real cost
// Build: make 09_back_to_back
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

// the active clocksource, so the numbers below have a name next to them (empty off Linux)
static std::string current_clocksource() {
    std::ifstream in("/sys/devices/system/clocksource/clocksource0/current_clocksource");
    std::string line;
    std::getline(in, line);
    return line;
}

int main() {
    // two timestamps with nothing in between: the delta is the cost
    using Clock = std::chrono::steady_clock; // CLOCK_MONOTONIC on Linux
    using ns = std::chrono::nanoseconds;
    std::vector<std::int64_t> d(1'000'000);
    for (auto& x : d) {
        auto t0 = Clock::now();              // vDSO: no system call
        auto t1 = Clock::now();              // reads the clocksource
        x = std::chrono::duration_cast<ns>(t1 - t0).count();
    }
    std::sort(d.begin(), d.end());           // then min, median, p99
    // typical with tsc: 15 to 30 ns; with hpet: 500 to 2000 ns
    // zeros: the clock ticks slower than the call returns

    const std::string source = current_clocksource();
    std::cout << "clocksource: " << (source.empty() ? "unknown (not Linux: the operating system picks the counter)" : source) << '\n';
    std::cout << "steady_clock tick: " << Clock::period::num << "/" << Clock::period::den << " s, is_steady: "
              << std::boolalpha << Clock::is_steady << '\n';

    const std::size_t n = d.size();
    auto at = [&](double q) { return d[std::min(n - 1, static_cast<std::size_t>(q * static_cast<double>(n)))]; };
    std::cout << "cost of one steady_clock::now() on this machine, " << n << " back to back pairs:\n";
    std::cout << "  min    " << d.front() << " ns\n";
    std::cout << "  median " << at(0.50) << " ns\n";
    std::cout << "  p99    " << at(0.99) << " ns\n";
    std::cout << "  p99.9  " << at(0.999) << " ns\n";
    std::cout << "  max    " << d.back() << " ns   (an interrupt or a preemption landed between the two reads)\n";

    const auto zeros = std::count(d.begin(), d.end(), std::int64_t{0});
    const auto first_nonzero = std::upper_bound(d.begin(), d.end(), std::int64_t{0});
    std::cout << "  zeros  " << zeros << " of " << n;
    if (zeros > 0 && first_nonzero != d.end())
        std::cout << "   (the clock is coarser than the call: smallest step seen " << *first_nonzero << " ns)";
    std::cout << '\n';

    // a steady clock never goes backwards: that is a correctness check, the timings are not
    if (d.front() < 0) {
        std::cout << "FAIL: steady_clock went backwards by " << -d.front() << " ns\n";
        return 1;
    }
    std::cout << "with hpet or acpi_pm as clocksource the median would be 500 to 2000 ns: every call a system call\n";
    return 0;
}
