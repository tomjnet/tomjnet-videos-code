// GPUs as System Accelerators in 7 Minutes - slide 3: a model of one offload
// Build: make 03_cost_model
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

// Typical orders of magnitude, not measurements: edit and rerun.
struct Model {
    double cpu_ns_per_op     = 1.0;    // one core, data already in RAM
    double gpu_ns_per_op     = 0.02;   // thousands of cores, in VRAM
    double launch_ns         = 5'000;  // kernel launch: a few us
    double copy_setup_ns     = 10'000; // fixed cost of each PCIe copy
    double link_bytes_per_ns = 25;     // PCIe 4.0 x16: about 25 GB/s
    double bytes_per_elem    = 12;     // two floats in, one float out
};
double cpu_ns(const Model& m, double n, double ops) {
    return n * ops * m.cpu_ns_per_op;  // zero PCIe crossings
}

// The harness of the Low Latency C++ Lab: warm up, repeat, keep minimum and median.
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
    const Model m;
    std::cout << "the model (typical orders of magnitude, not measurements)\n";
    std::cout << "  cpu_ns_per_op     " << m.cpu_ns_per_op << " ns\n";
    std::cout << "  gpu_ns_per_op     " << m.gpu_ns_per_op << " ns  ("
              << m.cpu_ns_per_op / m.gpu_ns_per_op << "x less per operation)\n";
    std::cout << "  launch_ns         " << m.launch_ns << " ns\n";
    std::cout << "  copy_setup_ns     " << m.copy_setup_ns << " ns per copy\n";
    std::cout << "  link_bytes_per_ns " << m.link_bytes_per_ns << "  (about "
              << m.link_bytes_per_ns << " GB/s)\n";
    std::cout << "  bytes_per_elem    " << m.bytes_per_elem << " bytes, which cost "
              << m.bytes_per_elem / m.link_bytes_per_ns << " ns per element on the link\n\n";

    std::cout << "CPU side of the model, vector add (1 operation per element)\n";
    for (double n : {1e3, 1e5, 1e7}) {
        std::cout << "  n = " << std::setw(10) << std::fixed << std::setprecision(0) << n
                  << "  cpu_ns = " << std::setw(12) << cpu_ns(m, n, 1) << "\n";
    }

    // One measurement, so the first parameter can be replaced by your own number.
    const std::size_t n = 1'000'000;
    static std::vector<float> a(n, 1.5f), b(n, 2.25f), c(n, 0.0f);
    BenchResult r = bench_ns([&] {
        for (std::size_t i = 0; i < n; ++i) c[i] = a[i] + b[i];
        sink(static_cast<std::uint64_t>(c[n / 2]));
    });
    std::cout << "\nthis machine, one core, c[i] = a[i] + b[i] over " << n << " floats\n";
    std::cout << std::setprecision(3);
    std::cout << "  min    " << r.min_ns / static_cast<double>(n) << " ns per element\n";
    std::cout << "  median " << r.median_ns / static_cast<double>(n) << " ns per element\n";
    std::cout << "  put your number in cpu_ns_per_op and run the next samples again\n";
    return 0;
}
