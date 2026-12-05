// CPU Pinning and a Complete Latency Experiment - slide 9: pinned against unpinned
// Build: make 09_pinned_vs_unpinned
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

#if defined(__linux__)
#include <cerrno>
#include <cstring>
#include <sched.h>
#endif

using Buffer = std::unique_ptr<std::uint64_t[]>;

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

// the code under test of slide 6: 64 dependent reads at fixed seed positions; n must be a power of two
static std::uint64_t work(const Buffer& data, std::size_t n) {
    thread_local std::uint64_t pos = 0x9E3779B97F4A7C15ULL;  // per thread: both runs start from the same seed
    std::uint64_t sum = 0;
    for (int hop = 0; hop < 64; ++hop) {
        std::uint64_t v = data[static_cast<std::size_t>((pos >> 40) & (n - 1))];
        sum += v;
        pos = (pos + v) * 6364136223846793005ULL + 1442695040888963407ULL;
    }
    return sum;
}

static bool pin_to_cpu(int cpu) {
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (sched_setaffinity(0, sizeof(set), &set) != 0) {
        std::cout << "sched_setaffinity(CPU " << cpu << ") refused: " << std::strerror(errno)
                  << " (this run stays unpinned; with that CPU available its tail would shrink)\n";
        return false;
    }
    return true;
#else
    std::cout << "this sample needs Linux: it would pin this run to CPU " << cpu
              << " with sched_setaffinity; here both runs are unpinned\n";
    return false;
#endif
}

static int current_cpu() {
#if defined(__linux__)
    return sched_getcpu();
#else
    return -1;
#endif
}

struct Report {
    double p50 = 0, p99 = 0, p999 = 0, max = 0;
    int cpu_changes = -1;      // CPU changes seen between iterations; -1: the OS does not tell us
    bool pinned = false;
};

// The whole recipe in its own thread: pin (or not), allocate, first touch, warm up, measure, sort.
static Report run_experiment(int cpu) {
    Report r;
    std::thread runner([&r, cpu] {
        if (cpu >= 0) r.pinned = pin_to_cpu(cpu);                 // 1 pin
        std::size_t n = 1u << 20;
        auto data = std::make_unique_for_overwrite<std::uint64_t[]>(n);   // 2 allocate after pinning
        for (std::size_t i = 0; i < n; ++i) data[i] = i;          // 3 first touch
        for (int i = 0; i < 1000; ++i) sink(work(data, n));       // 4 warm up
        std::vector<double> ns(100000);
        int last_cpu = current_cpu();
        int changes = 0;
        for (std::size_t i = 0; i < ns.size(); ++i) {             // 5 time each call
            if ((i & 255u) == 0 && last_cpu >= 0) {               // outside the timed region, every 256 calls
                int now = current_cpu();
                if (now != last_cpu) { ++changes; last_cpu = now; }
            }
            auto t0 = std::chrono::steady_clock::now();
            sink(work(data, n));
            auto t1 = std::chrono::steady_clock::now();
            ns[i] = std::chrono::duration<double, std::nano>(t1 - t0).count();
        }
        std::sort(ns.begin(), ns.end());                          // 6 sort, report
        double last = static_cast<double>(ns.size() - 1);
        auto pct = [&](double p) { return ns[static_cast<std::size_t>(p * last)]; };
        r.p50 = pct(0.50);
        r.p99 = pct(0.99);
        r.p999 = pct(0.999);
        r.max = ns.back();
        if (last_cpu >= 0) r.cpu_changes = changes;
    });
    runner.join();
    return r;
}

static void print_row(const char* name, const Report& r) {
    std::cout << std::fixed << std::setprecision(0) << std::left << std::setw(10) << name << std::right
              << std::setw(10) << r.p50 << std::setw(10) << r.p99 << std::setw(10) << r.p999 << std::setw(12) << r.max;
    if (r.cpu_changes >= 0) std::cout << std::setw(8) << r.cpu_changes;
    else std::cout << std::setw(8) << "n/a";
    std::cout << '\n';
}

int main() {
    std::cout << "nanoseconds per call of work, 100000 samples per run, this machine\n";

    // Same work, same sizes, two runs: only the pinning changes.
    // Each run is its own thread: affinity belongs to a thread.
    Report free_run = run_experiment(-1);   // the scheduler decides
    Report pinned   = run_experiment(2);    // pin, allocate, touch, time

    std::cout << std::left << std::setw(10) << "run" << std::right << std::setw(10) << "p50" << std::setw(10) << "p99"
              << std::setw(10) << "p99.9" << std::setw(12) << "max" << std::setw(8) << "moves" << '\n';
    print_row("unpinned", free_run);        // p50 p99 p99.9 max
    print_row("pinned",   pinned);
    // Medians are often close: most iterations hit a warm L1 anyway.
    // Tails differ: after a migration L1 and L2 are cold, so a few
    // iterations pay a burst of misses. Print the ratio, never assert.
    std::cout << std::setprecision(2);
    std::cout << "p99.9 ratio, this machine: "
              << free_run.p999 / pinned.p999 << '\n';

    std::cout << "moves = CPU changes seen between iterations (checked every 256 calls, outside the timed region)\n";
    if (!pinned.pinned) std::cout << "the second run could not pin itself, so both rows are unpinned runs\n";
    std::cout << "an idle machine shows a ratio near 1: load it (another busy program) and run again;\n"
                 "a virtual machine or WSL adds its own jitter to both rows, so take the numbers on real hardware\n";
    return 0;
}
