// GPUs as System Accelerators in 7 Minutes - slide 6: batching: pay the fixed cost once
// Build: make 06_batching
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

// 1'000 requests of 1'000 elements each, ops = 1. CPU total: 1 ms.
double one_by_one(const Model& m) {
    return 1'000 * gpu_ns(m, 1'000, 1);   // 1'000 launches: 25 ms
}
double one_batch(const Model& m) {
    return gpu_ns(m, 1'000 * 1'000, 1);   // one launch: about 0.5 ms
}
// Batching amortizes 2'000 copy setups and 1'000 launches into 2
// and 1. The first request now waits for the last: latency goes up.

int main() {
    const Model m;
    const double cpu = cpu_ns(m, 1'000.0 * 1'000.0, 1);
    std::cout << std::fixed;
    std::cout << "1000 requests of 1000 elements, vector add (typical numbers, not measurements)\n\n";
    std::cout << "  CPU, no offload  " << std::setw(8) << std::setprecision(3) << cpu / 1e6 << " ms\n";
    std::cout << "  GPU, one by one  " << std::setw(8) << std::setprecision(3) << one_by_one(m) / 1e6 << " ms  ("
              << std::setprecision(1) << one_by_one(m) / cpu << "x slower than the CPU)\n";
    std::cout << "  GPU, one batch   " << std::setw(8) << std::setprecision(3) << one_batch(m) / 1e6 << " ms  ("
              << std::setprecision(1) << cpu / one_batch(m) << "x faster than the CPU)\n\n";

    // Sweep the batch size: the total falls, the time one batch occupies the GPU grows.
    std::cout << std::setw(12) << "batch size" << std::setw(12) << "launches" << std::setw(14) << "total ms"
              << std::setw(16) << "one batch us" << "\n";
    for (int batch : {1, 10, 100, 1000}) {
        int launches = 1000 / batch;
        double per_batch = gpu_ns(m, 1000.0 * batch, 1);
        std::cout << std::setw(12) << batch << std::setw(12) << launches
                  << std::setw(14) << std::setprecision(3) << launches * per_batch / 1e6
                  << std::setw(16) << std::setprecision(1) << per_batch / 1e3 << "\n";
    }
    std::cout << "\nevery request in a batch gets its answer when the whole batch is done,\n";
    std::cout << "and the first one also waited for the batch to fill: throughput up, latency up\n";
    return 0;
}
