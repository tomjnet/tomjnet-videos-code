// TLBs, Page Walks and Huge Pages in 8 Minutes - slide 7: madvise(madv_hugepage): ask for 2 mib pages
// Build: make 07_madvise_huge
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <vector>

#if defined(__linux__)
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <sys/mman.h>
#endif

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

#if defined(__linux__)
// "AnonHugePages:  260096 kB" of this process, or -1 when the file or the line is missing
static long anon_huge_kb() {
    std::ifstream in("/proc/self/smaps_rollup");
    std::string key;
    while (in >> key) {
        if (key == "AnonHugePages:") {
            long kb = -1;
            in >> kb;
            return kb;
        }
    }
    return -1;
}

static std::string thp_switch() {
    std::ifstream in("/sys/kernel/mm/transparent_hugepage/enabled");
    std::string line;
    if (!std::getline(in, line)) return "not available";
    return line;
}
#endif

int main() {
    // the workload of slide 6: one byte per random page over 256 MiB, fixed seed
    constexpr std::size_t kBytes = 256u << 20, kPage = 4096;
    std::vector<std::uint32_t> order(kBytes / kPage);
    std::iota(order.begin(), order.end(), 0u);
    std::shuffle(order.begin(), order.end(), std::mt19937{42});

    auto touch = [&](const unsigned char* p) {
        std::uint64_t sum = 0;
        for (std::size_t pg : order) sum += p[pg * kPage];
        sink(sum);
    };
    const double pages = static_cast<double>(order.size());
    std::cout << std::fixed << std::setprecision(2);

#if defined(__linux__)
    (void)anon_huge_kb();                         // warm up read: opening a /proc file allocates by itself
    std::cout << "transparent_hugepage/enabled: " << thp_switch() << "\n\n";

    // baseline: the same mapping, but the kernel is told NOT to use huge pages, so the comparison is
    // honest even where the THP switch is set to always
    void* base = mmap(nullptr, kBytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED) {
        std::perror("mmap");
        std::cout << "no 256 MiB to map here: on real hardware you would see both timings and their ratio\n";
        return 0;
    }
    if (madvise(base, kBytes, MADV_NOHUGEPAGE) != 0) std::perror("madvise(MADV_NOHUGEPAGE)");
    std::memset(base, 1, kBytes);                 // first touch: 65536 page faults
    const long base_huge_kb = anon_huge_kb();
    const BenchResult normal = bench_ns([&] { touch(static_cast<unsigned char*>(base)); });
    munmap(base, kBytes);

    // same buffer, but ask for transparent huge pages before first touch
    void* p = mmap(nullptr, kBytes, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {                        // not on the slide: never touch a failed mapping
        std::perror("mmap");
        return 0;
    }
    if (madvise(p, kBytes, MADV_HUGEPAGE) != 0)   // may be refused:
        std::perror("madvise");                   // print and continue
    std::memset(p, 1, kBytes);   // first touch: 128 faults, not 65536
    const long huge_kb = anon_huge_kb();          // how much of the process really sits on 2 MiB pages
    auto huge = bench_ns([&] { touch(static_cast<unsigned char*>(p)); });
    // 2 MiB pages: 128 translations cover it, the walk has 3 levels
    munmap(p, kBytes);

    std::cout << "  4 KiB pages (MADV_NOHUGEPAGE): median " << normal.median_ns / pages << " ns per touch, min "
              << normal.min_ns / pages << " ns, AnonHugePages " << base_huge_kb << " kB (this machine)\n";
    std::cout << "  2 MiB pages (MADV_HUGEPAGE)  : median " << huge.median_ns / pages << " ns per touch, min "
              << huge.min_ns / pages << " ns, AnonHugePages " << huge_kb << " kB (this machine)\n";
    std::cout << "  ratio                        : " << normal.median_ns / huge.median_ns << "x (this machine)\n\n";
    if (huge_kb <= 0) {
        std::cout << "the kernel handed out no huge pages (THP set to never, or no contiguous 2 MiB free):\n"
                  << "the ratio is then about 1. With huge pages the random touch is often 1.5 to 3 times faster.\n";
    } else {
        std::cout << huge_kb / 2048 << " huge pages back the buffer: " << kBytes / (2u << 20)
                  << " translations instead of " << order.size() << ".\n"
                  << "Take the timing on real Linux hardware: a virtual machine adds a second level of translation.\n";
    }
    const std::uint64_t expected = 48u * static_cast<std::uint64_t>(order.size());
#else
    // no madvise here: run the same workload on the normal pages of this system, so the number to beat is visible
    std::vector<unsigned char> buffer(kBytes, 1);
    const BenchResult normal = bench_ns([&] { touch(buffer.data()); });
    std::cout << "  normal pages: median " << normal.median_ns / pages << " ns per touch, min "
              << normal.min_ns / pages << " ns (this machine)\n";
    std::cout << "this sample needs Linux: it would map the same 256 MiB with madvise(MADV_HUGEPAGE) and print the\n"
              << "time per touch with 2 MiB pages (128 translations instead of " << order.size() << ") and the ratio\n";
    const std::uint64_t expected = 24u * static_cast<std::uint64_t>(order.size());
#endif

    // correctness: every pass adds exactly one per page, whatever the page size underneath
    if (g_sink != expected) {
        std::cout << "FAIL: checksum " << g_sink << ", expected " << expected << "\n";
        return 1;
    }
    std::cout << "checksum ok: " << expected << " touches\n";
    return 0;
}
