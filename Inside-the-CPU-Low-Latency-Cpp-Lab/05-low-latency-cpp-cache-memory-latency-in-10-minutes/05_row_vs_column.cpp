// Cache, Memory and Latency in 10 Minutes: Why Data Layout Wins - slide 5: row order versus column order
// Build: make 05_row_vs_column
// Run:   ./05_row_vs_column        both traversals, timed
//        ./05_row_vs_column row    only the row traversal (for perf stat, see 10_perf_cache_misses.sh)
//        ./05_row_vs_column col    only the column traversal
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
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
    const int rows = 2000, cols = 2000;                       // 4 million ints, 16 MB
    std::vector<int> matrix(static_cast<std::size_t>(rows) * static_cast<std::size_t>(cols));
    for (std::size_t i = 0; i < matrix.size(); ++i) matrix[i] = static_cast<int>(i % 10);
    const int* m = matrix.data();

    // m is rows * cols ints in one block, row after row
    long long a = 0, b = 0;
    auto row_order = [&] {
        a = 0;
        for (int r = 0; r < rows; ++r)          // row order: stride 1,
            for (int c = 0; c < cols; ++c)      // one miss per 16 ints
                a += m[r * cols + c];
        sink(static_cast<std::uint64_t>(a));
    };
    auto column_order = [&] {
        b = 0;
        for (int c = 0; c < cols; ++c)          // column order: stride
            for (int r = 0; r < rows; ++r)      // of cols ints, a miss
                b += m[r * cols + c];           // on almost every read
        sink(static_cast<std::uint64_t>(b));
    };

    if (mode == "row" || mode == "col") {                     // one traversal only, for perf stat
        for (int i = 0; i < 20; ++i) {
            if (mode == "row") row_order(); else column_order();
        }
        std::cout << mode << " traversal, 20 passes, sum " << (mode == "row" ? a : b) << "\n";
        return 0;
    }

    BenchResult tr = bench_ns(row_order, 2, 11);
    BenchResult tc = bench_ns(column_order, 2, 11);
    std::cout << "matrix: " << rows << " x " << cols << " ints, one block, row after row\n";
    std::cout << "row order:    sum " << a << ", " << tr.median_ns / 1e6 << " ms median (this machine)\n";
    std::cout << "column order: sum " << b << ", " << tc.median_ns / 1e6 << " ms median (this machine)\n";
    if (tr.median_ns > 0.0) std::cout << "column / row: " << tc.median_ns / tr.median_ns << " times\n";
    std::cout << "same O(rows * cols), same additions, same sum: only the stride changed\n";
    return a == b ? 0 : 1;                                    // the only thing we assert
}
