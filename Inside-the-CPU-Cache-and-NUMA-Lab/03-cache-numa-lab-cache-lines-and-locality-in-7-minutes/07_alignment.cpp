// Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 7: alignment: one object, one line
// Build: make 07_alignment
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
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

// cache lines one object touches, from its offset inside a buffer
std::size_t lines_touched(std::size_t offset, std::size_t size) {
    return (offset + size - 1) / 64 - offset / 64 + 1;
}
struct Tick { std::uint64_t seq; double px[7]; };   // 64 bytes
alignas(64) static Tick book[1024];     // each Tick starts a line

static_assert(sizeof(Tick) == 64, "the slide counts on a 64 byte record");

// Random reads of 64 byte records packed back to back from `shift` bytes after a line boundary.
// Every read copies the whole record out with memcpy (no unaligned pointer is ever dereferenced).
static std::uint64_t read_records(const unsigned char* base, std::size_t shift,
                                  const std::vector<std::uint32_t>& order, std::size_t reads) {
    std::uint64_t total = 0;
    for (std::size_t k = 0; k < reads; ++k) {
        std::uint64_t words[8];
        std::memcpy(words, base + shift + std::size_t{order[k]} * 64, sizeof(words));
        for (std::uint64_t w : words) total += w;
    }
    return total;
}

static void fill_records(unsigned char* base, std::size_t shift, std::size_t count) {
    for (std::size_t r = 0; r < count; ++r) {
        std::uint64_t words[8];
        for (std::size_t j = 0; j < 8; ++j) words[j] = r * 8 + j;
        std::memcpy(base + shift + r * 64, words, sizeof(words));
    }
}

int main() {
    auto addr = reinterpret_cast<std::uintptr_t>(&book[1]);
    std::size_t at = addr % 64;             // 0: aligned, 1 line
    std::size_t packed = lines_touched(60, sizeof(Tick));  // 2 lines

    book[1].seq = 1;
    std::cout << "sizeof(Tick) = " << sizeof(Tick) << ", alignof(book) = 64, &book[1] % 64 = " << at
              << ", seq " << book[1].seq << "\n";
    std::cout << "lines_touched(0, 64)  = " << lines_touched(0, 64) << "   aligned record: one line\n";
    std::cout << "lines_touched(60, 64) = " << packed << "   packed at offset 60: two lines\n";
    std::cout << "lines_touched(60, 4)  = " << lines_touched(60, 4) << "   an int in the last 4 bytes still fits\n";
    std::cout << "lines_touched(62, 4)  = " << lines_touched(62, 4) << "   an int at offset 62 straddles\n";

    // the measurement: the same records, read in the same random order, aligned and then shifted by 60 bytes
    const std::size_t count = std::size_t{1} << 19;           // 512K records of 64 bytes: 32 MiB
    const std::size_t reads = std::size_t{1} << 17;           // 128K random reads per run
    std::vector<unsigned char> raw(count * 64 + 192);
    std::size_t skew = 0;                                     // bytes to the first line boundary inside raw
    while ((reinterpret_cast<std::uintptr_t>(raw.data() + skew) % 64) != 0) ++skew;
    unsigned char* base = raw.data() + skew;

    std::vector<std::uint32_t> order(count);
    std::iota(order.begin(), order.end(), std::uint32_t{0});
    std::mt19937 rng(64);
    for (std::size_t i = count - 1; i > 0; --i) std::swap(order[i], order[rng() % (i + 1)]);

    std::uint64_t sum_aligned = 0;
    std::uint64_t sum_straddle = 0;

    fill_records(base, 0, count);
    const BenchResult aligned = bench_ns([&] { sum_aligned = read_records(base, 0, order, reads); sink(sum_aligned); }, 2, 9);
    fill_records(base, 60, count);
    const BenchResult straddle = bench_ns([&] { sum_straddle = read_records(base, 60, order, reads); sink(sum_straddle); }, 2, 9);

    const double per = static_cast<double>(reads);
    std::cout << "random record reads, offset 0  (1 line each):  median " << aligned.median_ns / per
              << " ns per record, this machine\n";
    std::cout << "random record reads, offset 60 (2 lines each): median " << straddle.median_ns / per
              << " ns per record, this machine\n";
    std::cout << "straddling against aligned: " << straddle.median_ns / aligned.median_ns << "x, this machine\n";

    if (sum_aligned != sum_straddle) {
        std::cout << "FAILED: the two layouts returned different data\n";
        return 1;
    }
    return 0;
}
