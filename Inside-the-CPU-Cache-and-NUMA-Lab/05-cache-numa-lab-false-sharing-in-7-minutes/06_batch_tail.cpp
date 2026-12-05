// False Sharing in 7 Minutes: When Independent Threads Collide - slide 6: throughput and the tail
// Build: make 06_batch_tail
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

struct Counters {                      // a and b in one cache line
    std::atomic<std::uint64_t> a{0};
    std::atomic<std::uint64_t> b{0};
};

struct Padded {                        // one cache line per counter
    alignas(64) std::atomic<std::uint64_t> a{0};
    alignas(64) std::atomic<std::uint64_t> b{0};
};

template <class F>
static double time_ns(F&& f) {         // one steady_clock interval around f
    auto t0 = std::chrono::steady_clock::now();
    f();
    auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::nano>(t1 - t0).count();
}

// Tail: 1000 increments per sample while a neighbour keeps writing.
std::vector<double> batch_ns(auto& p, std::size_t samples) {
    std::atomic<bool> stop{false};
    std::thread noisy([&] { while (!stop) ++p.b; });
    std::vector<double> ns(samples);
    for (auto& t : ns)
        t = time_ns([&] { for (int i = 0; i < 1000; ++i) ++p.a; });
    stop = true;
    noisy.join();
    std::sort(ns.begin(), ns.end());   // read p50, p99, p99.9, max
    return ns;
}

static double pct(const std::vector<double>& sorted, double q) {
    auto i = static_cast<std::size_t>(q * static_cast<double>(sorted.size() - 1));
    return sorted[i];
}

static void report(const char* name, const std::vector<double>& ns) {
    std::cout << std::left << std::setw(18) << name << std::right << std::fixed << std::setprecision(1)
              << std::setw(10) << pct(ns, 0.50) / 1000.0 << std::setw(10) << pct(ns, 0.99) / 1000.0
              << std::setw(10) << pct(ns, 0.999) / 1000.0 << std::setw(10) << ns.back() / 1000.0 << "\n";
}

int main() {
    const std::size_t samples = 5000;  // 5000 batches of 1000 increments per layout

    Counters one_line;
    Padded own_lines;
    batch_ns(one_line, 200);           // warm up: threads, pages, caches
    batch_ns(own_lines, 200);
    const std::uint64_t warm = 200ull * 1000ull;

    auto shared = batch_ns(one_line, samples);
    auto padded = batch_ns(own_lines, samples);

    std::cout << "nanoseconds per increment (batch time / 1000), this machine:\n";
    std::cout << std::left << std::setw(18) << "layout" << std::right << std::setw(10) << "p50" << std::setw(10)
              << "p99" << std::setw(10) << "p99.9" << std::setw(10) << "max" << "\n";
    report("one shared line", shared);
    report("one line each", padded);
    std::cout << "p50 ratio = " << pct(shared, 0.50) / pct(padded, 0.50) << "\n";
    std::cout << "with padding the neighbour is invisible: what is left in the tail is the operating system\n";
    std::cout << "equal rows mean both threads shared one physical core, or a virtual machine: use real hardware\n";

    const std::uint64_t expected = warm + samples * 1000ull;
    if (one_line.a != expected || own_lines.a != expected) {
        std::cout << "FAIL: the measured counter lost an increment\n";
        return 1;
    }
    std::cout << "measured counter = " << expected << " in both layouts, neighbour wrote " << one_line.b
              << " and " << own_lines.b << " times\n";
    return 0;
}
