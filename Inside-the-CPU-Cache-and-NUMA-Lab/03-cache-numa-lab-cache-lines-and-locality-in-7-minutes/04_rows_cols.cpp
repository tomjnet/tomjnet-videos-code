// Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 4: rows against columns
// Build: make 04_rows_cols
// Run:   ./04_rows_cols         both walks, timed, with the ratio
//        ./04_rows_cols rows    only the row walk (for perf stat, see 08_perf_stat.sh)
//        ./04_rows_cols cols    only the column walk
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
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

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "both";
    if (mode != "both" && mode != "rows" && mode != "cols") {
        std::cout << "usage: 04_rows_cols [rows|cols]\n";
        return 0;
    }

    constexpr std::size_t N = 2048;          // 2048 x 2048 ints: 16 MiB
    std::vector<int> m(N * N);
    std::mt19937 rng(2048);
    for (int& x : m) x = static_cast<int>(rng() & 0xFF);

    long long sum = 0;
    long long rows_sum = 0;
    long long cols_sum = 0;

    auto by_rows = [&] {
        sum = 0;
        // by rows: memory order, 1 new cache line per 16 elements
        for (std::size_t r = 0; r < N; ++r)
            for (std::size_t c = 0; c < N; ++c)
                sum += m[r * N + c];
        rows_sum = sum;
        sink(static_cast<std::uint64_t>(sum));
    };
    auto by_cols = [&] {
        sum = 0;
        // by columns: jumps 8 KiB each step, 1 new cache line per element
        for (std::size_t c = 0; c < N; ++c)
            for (std::size_t r = 0; r < N; ++r)
                sum += m[r * N + c];
        cols_sum = sum;
        sink(static_cast<std::uint64_t>(sum));
    };

    const double elements = static_cast<double>(N * N);
    std::cout << "matrix: " << N << " x " << N << " int, " << (N * N * sizeof(int)) / (1024 * 1024)
              << " MiB, one row is " << (N * sizeof(int)) / 1024 << " KiB\n";

    if (mode == "rows") {
        for (int i = 0; i < 8; ++i) by_rows();               // long enough for perf stat to see the walk
        std::cout << "rows: sum " << rows_sum << "\n";
        return 0;
    }
    if (mode == "cols") {
        for (int i = 0; i < 8; ++i) by_cols();
        std::cout << "cols: sum " << cols_sum << "\n";
        return 0;
    }

    const BenchResult rows = bench_ns(by_rows, 1, 7);
    const BenchResult cols = bench_ns(by_cols, 1, 7);
    std::cout << "by rows:    median " << rows.median_ns / elements << " ns per element, min "
              << rows.min_ns / elements << ", this machine\n";
    std::cout << "by columns: median " << cols.median_ns / elements << " ns per element, min "
              << cols.min_ns / elements << ", this machine\n";
    std::cout << "columns against rows: " << cols.median_ns / rows.median_ns << "x, this machine\n";
    std::cout << "same sum both ways: " << rows_sum << "\n";

    if (rows_sum != cols_sum) {
        std::cout << "FAILED: the two walks disagree (" << rows_sum << " against " << cols_sum << ")\n";
        return 1;
    }
    return 0;
}
