// GPUs as System Accelerators in 7 Minutes - slide 5: the crossover and arithmetic intensity
// Build: make 05_crossover
#include <cmath>
#include <iomanip>
#include <iostream>

// The model of slides 3 and 4: typical orders of magnitude, not measurements.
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
double gpu_ns(const Model& m, double n, double ops) {
    double copy = 2 * m.copy_setup_ns            // copy in, copy out
                + n * m.bytes_per_elem / m.link_bytes_per_ns;
    return copy + m.launch_ns + n * ops * m.gpu_ns_per_op;
}

// Break even n: the fixed cost divided by what each element saves.
double crossover(const Model& m, double ops) {
    double fixed = 2 * m.copy_setup_ns + m.launch_ns;
    double saved = ops * (m.cpu_ns_per_op - m.gpu_ns_per_op)
                 - m.bytes_per_elem / m.link_bytes_per_ns;
    return saved > 0 ? fixed / saved : -1;  // -1: the GPU never wins
}
// ops = 1   (vector add): n about 50'000, speedup tops out near 2x
// ops = 100 (heavy math): n about 256,    speedup close to 40x
// ops = 1 on PCIe 3.0 x4 (4 bytes per ns): -1, transfer bound

static int report(const char* link, const Model& m) {
    int bad = 0;
    std::cout << link << "\n";
    std::cout << std::setw(8) << "ops" << std::setw(14) << "ops per byte" << std::setw(16) << "crossover n"
              << std::setw(16) << "max speedup" << "\n";
    for (double ops : {1.0, 2.0, 5.0, 10.0, 100.0}) {
        double n = crossover(m, ops);
        double per_elem_gpu = ops * m.gpu_ns_per_op + m.bytes_per_elem / m.link_bytes_per_ns;
        std::cout << std::setw(8) << std::fixed << std::setprecision(0) << ops
                  << std::setw(14) << std::setprecision(2) << ops / m.bytes_per_elem;
        if (n < 0) {
            std::cout << std::setw(16) << "never" << std::setw(16) << "below 1x" << "\n";
            continue;
        }
        std::cout << std::setw(16) << std::setprecision(0) << n
                  << std::setw(15) << std::setprecision(1) << ops * m.cpu_ns_per_op / per_elem_gpu << "x\n";
        // Correctness check: at the crossover both sides of the model cost the same.
        if (std::fabs(cpu_ns(m, n, ops) - gpu_ns(m, n, ops)) > 1e-6 * cpu_ns(m, n, ops)) ++bad;
    }
    std::cout << "\n";
    return bad;
}

int main() {
    Model gen4;                        // the defaults: PCIe 4.0 x16
    Model gen3_x4;
    gen3_x4.link_bytes_per_ns = 4;     // PCIe 3.0 x4: about 4 GB/s

    std::cout << "arithmetic intensity: operations per byte moved (typical numbers, not measurements)\n\n";
    int bad = report("PCIe 4.0 x16, about 25 bytes per ns", gen4);
    bad += report("PCIe 3.0 x4, about 4 bytes per ns", gen3_x4);
    std::cout << "max speedup = the limit for a very large n: the fixed cost is gone, the bytes are not\n";
    if (bad != 0) {
        std::cout << "FAIL: cpu_ns and gpu_ns differ at the crossover\n";
        return 1;
    }
    return 0;
}
