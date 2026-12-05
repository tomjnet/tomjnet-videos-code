// clock_gettime in 8 Minutes: Measuring Short Events Correctly - slide 4: resolution is not cost
// Build: make 04_resolution
#include <algorithm>
#include <chrono>
#include <iostream>

#if defined(__linux__)
#include <time.h>

static long gap_of_pair(clockid_t id) {
    timespec a{}, b{};
    clock_gettime(id, &a);
    clock_gettime(id, &b);
    return (b.tv_sec - a.tv_sec) * 1000000000L + (b.tv_nsec - a.tv_nsec);
}

static void report(const char* name, clockid_t id) {
    timespec res{};
    if (clock_getres(id, &res) != 0) {
        std::cout << "  " << name << ": not available on this kernel\n";
        return;
    }
    long step = 0;                               // smallest step the clock was seen to take
    (void)gap_of_pair(id);                       // the first pair warms up the vDSO page and is not counted
    long total = 0;
    constexpr int kPairs = 100000;
    for (int i = 0; i < kPairs; ++i) {
        const long gap = gap_of_pair(id);
        total += gap;
        if (gap > 0 && (step == 0 || gap < step)) step = gap;
    }
    std::cout << "  " << name << ": clock_getres " << res.tv_sec * 1000000000L + res.tv_nsec
              << " ns, smallest step seen " << step << " ns, mean gap of an empty read pair "
              << static_cast<double>(total) / kPairs << " ns\n";
}
#endif

int main() {
#if defined(__linux__)
    // clock_getres: the smallest step the clock can report
    timespec res{};
    clock_getres(CLOCK_MONOTONIC, &res);         // typical: 1 ns
    long step_ns = res.tv_nsec;

    // resolution is not cost: a 1 ns step still takes
    // about 20 ns to read, so two reads are never 1 ns apart
    timespec a{}, b{};
    clock_gettime(CLOCK_MONOTONIC, &a);
    clock_gettime(CLOCK_MONOTONIC, &b);
    long gap_ns = (b.tv_sec - a.tv_sec) * 1000000000L
                + (b.tv_nsec - a.tv_nsec);       // the real floor

    std::cout << "CLOCK_MONOTONIC on this machine: step " << step_ns << " ns, first empty read pair "
              << gap_ns << " ns (cold: the first pair is the slowest)\n\n";
    std::cout << "resolution against the floor, 100000 empty pairs per clock (this machine):\n";
    report("CLOCK_REALTIME        ", CLOCK_REALTIME);
    report("CLOCK_MONOTONIC       ", CLOCK_MONOTONIC);
    report("CLOCK_MONOTONIC_RAW   ", CLOCK_MONOTONIC_RAW);
    report("CLOCK_MONOTONIC_COARSE", CLOCK_MONOTONIC_COARSE);
    std::cout << "  a coarse clock only advances on the kernel tick, so its read is the cheapest\n";
    std::cout << "  a step larger than clock_getres (100 ns is typical in a virtual machine such as WSL) means\n"
                 "  the clocksource counts in coarser units than the call admits: take timings on real hardware\n\n";
#else
    std::cout << "this sample needs Linux: clock_getres and the gap of an empty clock_gettime pair per clock\n\n";
#endif

    // portable: the same two numbers for std::chrono::steady_clock
    using Clock = std::chrono::steady_clock;
    const double tick_ns = 1e9 * static_cast<double>(Clock::period::num) / static_cast<double>(Clock::period::den);
    double step = 0.0;
    double total = 0.0;
    constexpr int kPairs = 100000;
    for (int i = 0; i < kPairs; ++i) {
        auto t0 = Clock::now();
        auto t1 = Clock::now();
        const double gap = std::chrono::duration<double, std::nano>(t1 - t0).count();
        total += gap;
        if (gap > 0.0) step = (step == 0.0) ? gap : std::min(step, gap);
    }
    std::cout << "steady_clock: tick of the type " << tick_ns << " ns, smallest step seen " << step
              << " ns, mean gap of an empty pair " << total / kPairs << " ns (this machine)\n";
    std::cout << "the gap, not the resolution, is the floor of anything timed with one read pair\n";
    return 0;
}
