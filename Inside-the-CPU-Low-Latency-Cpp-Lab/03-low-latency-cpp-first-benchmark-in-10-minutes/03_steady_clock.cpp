// My First C++ Performance Benchmark: Measure Before You Optimize - slide 3: the clock: steady_clock, not system_clock
// Build: make 03_steady_clock
#include <chrono>
#include <cstdint>
#include <iostream>
#include <type_traits>

static volatile std::uint64_t g_work = 0;

// the code under test: a million multiply and add steps, with a result that is kept alive
static void work() {
    std::uint64_t acc = 1;
    for (std::uint32_t i = 0; i < 1'000'000; ++i) acc = acc * 6364136223846793005ULL + i;
    g_work = g_work + acc;
}

// smallest step we can observe between two readings of a clock
template <class Clock>
static double observed_tick_ns() {
    double best = 1e18;
    for (int i = 0; i < 1000; ++i) {
        auto a = Clock::now();
        auto b = Clock::now();
        while (b == a) b = Clock::now();
        double d = std::chrono::duration<double, std::nano>(b - a).count();
        if (d > 0.0 && d < best) best = d;
    }
    return best;
}

int main() {
    // steady_clock: monotonic, never adjusted: made for intervals
    auto t0 = std::chrono::steady_clock::now();
    work();                                // the code under test
    auto t1 = std::chrono::steady_clock::now();
    double ns = std::chrono::duration<double, std::nano>(
        t1 - t0).count();

    // system_clock: the wall clock. NTP or the user can move it,
    // even backwards: right for dates, wrong for benchmarks
    static_assert(std::chrono::steady_clock::is_steady);

    const char* alias = "another clock";
    if (std::is_same_v<std::chrono::high_resolution_clock, std::chrono::steady_clock>) alias = "steady_clock";
    if (std::is_same_v<std::chrono::high_resolution_clock, std::chrono::system_clock>) alias = "system_clock";

    std::cout << std::boolalpha;
    std::cout << "work() took " << ns << " ns (this machine, one run: not a benchmark yet)\n";
    std::cout << "steady_clock::is_steady           " << std::chrono::steady_clock::is_steady << "\n";
    std::cout << "system_clock::is_steady           " << std::chrono::system_clock::is_steady << "\n";
    std::cout << "high_resolution_clock::is_steady  " << std::chrono::high_resolution_clock::is_steady << "\n";
    std::cout << "high_resolution_clock is an alias of " << alias << " in this standard library\n";
    std::cout << "steady_clock smallest observed step: " << observed_tick_ns<std::chrono::steady_clock>()
              << " ns (this machine)\n";
    std::cout << "system_clock smallest observed step: " << observed_tick_ns<std::chrono::system_clock>()
              << " ns (this machine)\n";
    return 0;
}
