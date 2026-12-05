// Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 5: the stride sweep
// Build: make 05_stride_sweep
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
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

static double first_ns = 0.0;                                 // cost per touch at stride 1, the baseline

static void report(std::size_t stride, double ns_per_touch) {
    if (stride == 1) first_ns = ns_per_touch;
    std::cout << "  stride " << std::setw(2) << stride << " ints (" << std::setw(3) << stride * sizeof(int)
              << " bytes): " << std::fixed << std::setprecision(3) << std::setw(8) << ns_per_touch
              << " ns per touched element, " << std::setprecision(1) << ns_per_touch / first_ns
              << "x stride 1, this machine\n";
}

int main() {
    const std::size_t n = (std::size_t{64} << 20) / sizeof(int);   // 64 MiB of int: far beyond the caches
    std::vector<std::uint32_t> a(n);                                // 4 byte elements, as the int of the slide
    for (std::size_t i = 0; i < n; ++i) a[i] = static_cast<std::uint32_t>(i & 0xFF);   // first touch: real pages

    std::cout << "array: " << n << " ints, " << (n * sizeof(int)) / (1024 * 1024) << " MiB\n";

    // touch every stride-th int of 64 MiB: cost per touched element
    for (std::size_t stride = 1; stride <= 64; stride *= 2) {
        auto r = bench_ns([&] {
            std::uint64_t s = 0;
            for (std::size_t i = 0; i < n; i += stride) s += a[i];
            sink(s);
        });
        report(stride, r.median_ns / double(n / stride));
    }   // stride 16 is 64 bytes: from here on, 1 line per touch

    std::cout << "read the knee: the cost per touch climbs while touches share a 64 byte line\n"
              << "(stride 1 to 8) and stops doubling from stride 16 on, where every touch is a new line.\n"
              << "what growth remains after the knee is the prefetcher falling behind the bigger jumps.\n"
              << "at stride 1 the compiler may vectorize the sum, which makes the first step look bigger.\n";
    return 0;
}
