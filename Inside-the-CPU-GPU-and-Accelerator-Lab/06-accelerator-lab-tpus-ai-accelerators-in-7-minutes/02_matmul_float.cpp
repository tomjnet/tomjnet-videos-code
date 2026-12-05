// TPUs and AI Accelerators in 7 Minutes - slide 2: tensor workloads are matrix multiplies
// Build: make 02_matmul_float
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

struct BenchResult { double min_ns; double median_ns; };

template <class F>
static BenchResult bench_ns(F&& f, int warmup = 1, int repeats = 5) {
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

// C = A * B, all n x n, row major: the hot loop of a dense layer
// n*n*n multiply and accumulate (MAC) steps, no branches
void matmul(const float* a, const float* b, float* c, int n) {
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) {
            float acc = 0.0f;                     // one output cell
            for (int k = 0; k < n; ++k)
                acc += a[i * n + k] * b[k * n + j];    // one MAC step
            c[i * n + j] = acc;
        }
}

// the same bits on every toolchain: a float in [-1, 1) straight from the generator
static float next_unit(std::mt19937& rng) {
    return static_cast<float>(rng() >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

int main() {
    // a 2 x 2 product first, so the loop can be checked on paper
    const float a2[] = {1.0f, 2.0f, 3.0f, 4.0f};
    const float b2[] = {5.0f, 6.0f, 7.0f, 8.0f};
    float c2[4] = {};
    matmul(a2, b2, c2, 2);
    std::cout << "2 x 2 check: [" << c2[0] << ' ' << c2[1] << "; " << c2[2] << ' ' << c2[3]
              << "]  expected [19 22; 43 50]\n";
    if (c2[0] != 19.0f || c2[1] != 22.0f || c2[2] != 43.0f || c2[3] != 50.0f) {
        std::cout << "matmul is wrong\n";
        return 1;
    }

    std::cout << "\nMAC steps of one n x n product (n*n*n):\n" << std::fixed;
    for (int n : {64, 256, 1024, 4096}) {
        const double steps = 1.0 * n * n * n;
        const double kib = 3.0 * n * n * 4.0 / 1024.0;
        std::cout << "  n = " << std::setw(4) << n << "  " << std::setw(12) << std::setprecision(0) << steps
                  << " steps, " << std::setw(7) << kib << " KiB in three float matrices\n";
    }

    const int n = 256;
    const std::size_t cells = static_cast<std::size_t>(n) * static_cast<std::size_t>(n);
    std::mt19937 rng(42);
    std::vector<float> a(cells), b(cells), c(cells);
    for (std::size_t i = 0; i < cells; ++i) { a[i] = next_unit(rng); b[i] = next_unit(rng); }

    const BenchResult r = bench_ns([&] {
        matmul(a.data(), b.data(), c.data(), n);
        sink(static_cast<std::uint64_t>(c[cells / 2] * 1000.0f + 100000.0f));
    });
    const double macs = 1.0 * n * n * n;
    std::cout << "\nnaive float matmul, n = " << n << ", this machine:\n" << std::setprecision(2);
    std::cout << "  min " << r.min_ns / 1e6 << " ms, median " << r.median_ns / 1e6 << " ms\n";
    std::cout << "  about " << r.min_ns / macs << " ns per MAC step on one core\n";
    std::cout << "one step, repeated n*n*n times, no branches: the best case for special hardware\n";
    return 0;
}
