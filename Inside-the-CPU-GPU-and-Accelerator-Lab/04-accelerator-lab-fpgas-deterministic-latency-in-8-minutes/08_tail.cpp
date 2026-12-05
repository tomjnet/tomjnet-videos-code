// FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 8: deterministic latency: no tail
// Build: make 08_tail
#include <algorithm>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

// CPU path: a fast median plus rare stalls (cache miss, IRQ,
// context switch). FPGA path: depth times period, every time.
double cpu_ns(std::mt19937& rng) {
    double ns = 800.0 + rng() % 200;         // typical software path
    if (rng() % 50 == 0) ns += 20000.0;      // 2 percent: a stall
    return ns;
}
double fpga_ns() { return 4 * 4.0; }         // 16 ns, no tail
// Print median, p99 and max of both: only one has a tail.

static double percentile(const std::vector<double>& sorted, double p) {
    std::size_t i = static_cast<std::size_t>(p * static_cast<double>(sorted.size() - 1));
    return sorted[i];
}

static void report(const char* name, std::vector<double> v) {
    std::sort(v.begin(), v.end());
    std::cout << std::left << std::setw(14) << name << std::right
              << std::setw(10) << percentile(v, 0.50)
              << std::setw(10) << percentile(v, 0.99)
              << std::setw(10) << percentile(v, 0.999)
              << std::setw(10) << v.back()
              << std::setw(10) << v.back() / percentile(v, 0.50) << '\n';
}

static void histogram(const char* name, const std::vector<double>& v, double lo, double hi, int buckets) {
    std::vector<int> count(static_cast<std::size_t>(buckets) + 1, 0);   // the last bucket collects everything above hi
    for (double ns : v) {
        int b = ns >= hi ? buckets : static_cast<int>((ns - lo) / (hi - lo) * buckets);
        ++count[static_cast<std::size_t>(b < 0 ? 0 : b)];
    }
    std::cout << '\n' << name << '\n';
    for (int b = 0; b <= buckets; ++b) {
        double from = lo + (hi - lo) * b / buckets;
        int n = count[static_cast<std::size_t>(b)];
        int stars = n == 0 ? 0 : 1 + n * 50 / static_cast<int>(v.size());
        std::cout << (b == buckets ? "  above " : "  from  ") << std::setw(7) << from << " ns "
                  << std::setw(7) << n << ' ' << std::string(static_cast<std::size_t>(stars), '*') << '\n';
    }
}

int main() {
    const int n = 100000;
    std::mt19937 rng(42);                     // fixed seed: every run and every toolchain does the same work
    std::vector<double> cpu, fpga;
    cpu.reserve(n);
    fpga.reserve(n);
    for (int i = 0; i < n; ++i) {
        cpu.push_back(cpu_ns(rng));
        fpga.push_back(fpga_ns());
    }

    std::cout << "a model with typical orders of magnitude, not a measurement: " << n << " packets per path\n\n";
    std::cout << std::fixed << std::setprecision(0);
    std::cout << "path            median       p99     p99.9       max   max/med\n";
    report("CPU software", cpu);
    report("FPGA pipeline", fpga);

    histogram("CPU software path: a tight body and a tail far to the right", cpu, 800.0, 1000.0, 4);
    histogram("FPGA pipeline: one bucket", fpga, 0.0, 40.0, 4);

    std::cout << "\nthe median tells you how fast the path usually is, the p99 tells you who loses the trade\n";
    std::cout << "a real card adds the network interface and the transceivers: tens to hundreds of ns wire to wire,\n";
    std::cout << "but still the same number of clocks for every packet\n";
    return 0;
}
