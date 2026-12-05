// Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes - slide 6: chase: nanoseconds per hop
// Build: make 06_chase
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <utility>
#include <vector>

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

struct BenchResult { double min_ns; double median_ns; };

template <class F>
static BenchResult bench_ns(F&& f, int warmup = 3, int repeats = 21) {
    for (int i = 0; i < warmup; ++i) f();                     // warm up: caches, branch predictor, page faults
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(repeats));
    for (int i = 0; i < repeats; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        f();
        auto t1 = std::chrono::steady_clock::now();
        samples.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count());
    }
    std::sort(samples.begin(), samples.end());
    return BenchResult{samples.front(), samples[samples.size() / 2]};
}

// the chain of slide 5: one random cycle through every slot
static std::vector<std::uint32_t> make_chain(std::size_t slots) {
    std::vector<std::uint32_t> next(slots);
    std::iota(next.begin(), next.end(), 0u);
    std::mt19937 rng(42);
    for (std::size_t i = slots - 1; i > 0; --i) {
        std::size_t j = rng() % i;
        std::swap(next[i], next[j]);
    }
    return next;
}

// every hop needs the previous load: misses cannot overlap
std::uint32_t chase(const std::vector<std::uint32_t>& next,
                    std::uint32_t i, std::size_t hops) {
    for (std::size_t h = 0; h < hops; ++h) i = next[i];
    return i;                       // one cache line touched per hop
}
// sizes: 16 KiB, 256 KiB, 4 MiB, 64 MiB of 4 byte slots
// pos = chase(next, pos, hops);   ns per hop = median / hops

int main() {
    struct Size { const char* name; std::size_t bytes; };
    const Size sizes[] = {
        {"16 KiB", std::size_t{16} << 10},
        {"256 KiB", std::size_t{256} << 10},
        {"4 MiB", std::size_t{4} << 20},
        {"64 MiB", std::size_t{64} << 20},
    };
    const std::size_t hops = std::size_t{1} << 19;

    // correctness first: a full lap over the smallest chain must come back to slot 0, and not earlier
    {
        std::vector<std::uint32_t> small = make_chain(sizes[0].bytes / sizeof(std::uint32_t));
        bool early = false;
        std::uint32_t p = 0;
        for (std::size_t h = 1; h < small.size(); ++h) {
            p = chase(small, p, 1);
            if (p == 0) early = true;
        }
        p = chase(small, p, 1);
        if (early || p != 0) {
            std::cout << "FAIL: the chain is not one single cycle\n";
            return 1;
        }
        std::cout << "one lap over " << small.size() << " slots returns to slot 0: the chain is one cycle\n\n";
    }

    std::cout << "pointer chasing, " << hops << " hops per run, this machine\n";
    std::cout << "  buffer      ns per hop (median)   ns per hop (min)   against 16 KiB\n";
    std::cout << std::fixed << std::setprecision(2);
    double first = 0.0;
    for (const Size& s : sizes) {
        std::vector<std::uint32_t> next = make_chain(s.bytes / sizeof(std::uint32_t));
        std::uint32_t pos = 0;
        BenchResult r = bench_ns([&] {
            pos = chase(next, pos, hops);        // continues where the last run stopped
            sink(pos);
        }, 2, 9);
        double median = r.median_ns / static_cast<double>(hops);
        double best = r.min_ns / static_cast<double>(hops);
        if (first == 0.0) first = median;
        std::cout << "  " << std::left << std::setw(10) << s.name << std::right << std::setw(14) << median
                  << std::setw(22) << best << std::setw(15) << median / first << "x\n";
    }
    std::cout << "\na step appears where the working set leaves a cache level (compare with lscpu -C)\n";
    std::cout << "typical shape: about 1 ns in L1, a few in L2, 10 to 40 in L3, near 100 in DRAM\n";
    std::cout << "the 64 MiB row also pays for address translation (TLB misses): episode 6\n";
    std::cout << "timings from a VM or a busy machine are noisy: repeat on real Linux hardware\n";
    return 0;
}
