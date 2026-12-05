// GPUs as System Accelerators in 7 Minutes - slide 4: small n against large n
// Build: make 04_small_large
#include <iomanip>
#include <iostream>
#include <string>

// The model of slide 3: typical orders of magnitude, not measurements.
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

// Two PCIe crossings and one kernel launch around the compute.
double gpu_ns(const Model& m, double n, double ops) {
    double copy = 2 * m.copy_setup_ns            // copy in, copy out
                + n * m.bytes_per_elem / m.link_bytes_per_ns;
    return copy + m.launch_ns + n * ops * m.gpu_ns_per_op;
}
// n = 1'000:      CPU 1 us,  GPU about 25 us: the CPU wins
// n = 10'000'000: CPU 10 ms, GPU about 5 ms:  the GPU wins, by 2x

static std::string fixed_str(double x, int decimals) {
    std::string s = std::to_string(x);               // six decimals
    std::size_t dot = s.find('.');
    if (decimals == 0) return s.substr(0, dot);
    return s.substr(0, dot + 1 + static_cast<std::size_t>(decimals));
}

static std::string pretty(double ns) {
    const char* unit = " ns";
    if (ns >= 1e6) { ns /= 1e6; unit = " ms"; }
    else if (ns >= 1e3) { ns /= 1e3; unit = " us"; }
    return fixed_str(ns, 2) + unit;
}

int main() {
    const Model m;
    std::cout << "vector add, 1 operation per element (typical numbers, not measurements)\n\n";
    std::cout << std::setw(12) << "n" << std::setw(14) << "CPU" << std::setw(14) << "GPU"
              << std::setw(12) << "transfer" << std::setw(10) << "winner" << std::setw(10) << "ratio" << "\n";
    for (double n : {1e3, 1e4, 1e5, 1e6, 1e7}) {
        double cpu = cpu_ns(m, n, 1);
        double gpu = gpu_ns(m, n, 1);
        double copy = 2 * m.copy_setup_ns + n * m.bytes_per_elem / m.link_bytes_per_ns;
        bool gpu_wins = gpu < cpu;
        double ratio = gpu_wins ? cpu / gpu : gpu / cpu;
        std::cout << std::setw(12) << fixed_str(n, 0)
                  << std::setw(14) << pretty(cpu) << std::setw(14) << pretty(gpu)
                  << std::setw(12) << fixed_str(100.0 * copy / gpu, 0) + "%"
                  << std::setw(10) << (gpu_wins ? "GPU" : "CPU")
                  << std::setw(10) << fixed_str(ratio, 1) + "x" << "\n";
    }
    std::cout << "\ntransfer = share of the GPU time spent on the two PCIe copies\n";
    std::cout << "the GPU cores are " << m.cpu_ns_per_op / m.gpu_ns_per_op
              << "x faster per operation, yet the task tops out near 2x:\n";
    std::cout << "a transfer bound task, the link sets the speed\n";
    return 0;
}
