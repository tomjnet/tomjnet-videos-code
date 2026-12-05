// TLBs, Page Walks and Huge Pages in 8 Minutes - slide 6: the workload: one byte per random page
// Build: make 06_random_touch
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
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

int main() {
    // 256 MiB, one byte per random page: 65536 pages of 4 KiB
    constexpr std::size_t kBytes = 256u << 20, kPage = 4096;
    std::vector<std::uint32_t> order(kBytes / kPage);  // page numbers
    std::iota(order.begin(), order.end(), 0u);
    std::shuffle(order.begin(), order.end(), std::mt19937{42});

    auto touch = [&](const unsigned char* p) {   // p: the buffer
        std::uint64_t sum = 0;
        for (std::size_t pg : order) sum += p[pg * kPage];  // TLB miss
        sink(sum);          // 64 entries x 4 KiB reach only 256 KiB
    };

    // the buffer: every byte is 1, so one pass must add exactly one per page; filling it is the first touch
    std::vector<unsigned char> buffer(kBytes, 1);
    const std::vector<std::uint32_t> shuffled = order;

    // same pages, same count, two orders: the lambda reads "order" by reference
    std::iota(order.begin(), order.end(), 0u);
    const BenchResult in_order = bench_ns([&] { touch(buffer.data()); });
    order = shuffled;
    const BenchResult scattered = bench_ns([&] { touch(buffer.data()); });

    const double pages = static_cast<double>(order.size());
    std::cout << "one byte per page over " << (kBytes >> 20) << " MiB: " << order.size() << " pages of " << kPage
              << " bytes, " << (order.size() * 64 >> 20) << " MiB of cache lines touched\n\n";
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "  pages in order : min " << in_order.min_ns / pages << " ns per touch, median "
              << in_order.median_ns / pages << " ns (this machine)\n";
    std::cout << "  pages shuffled : min " << scattered.min_ns / pages << " ns per touch, median "
              << scattered.median_ns / pages << " ns (this machine)\n";
    std::cout << "  ratio          : " << scattered.median_ns / in_order.median_ns << "x (this machine)\n\n";
    std::cout << "the shuffled order needs " << order.size() << " translations and a TLB holds about 64 plus 1536:\n"
              << "nearly every touch pays a page walk. Where transparent huge pages are set to always, this\n"
              << "buffer may already sit on 2 MiB pages: 07_madvise_huge controls the page size explicitly.\n";

    // correctness: 48 passes (2 x (3 warm up + 21 repeats)), each adds one per page
    const std::uint64_t expected = 48u * static_cast<std::uint64_t>(order.size());
    if (g_sink != expected) {
        std::cout << "FAIL: checksum " << g_sink << ", expected " << expected << "\n";
        return 1;
    }
    std::cout << "checksum ok: " << expected << " touches\n";
    return 0;
}
