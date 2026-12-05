// Read a GPU Kernel Like Hardware in 10 Minutes - slide 4: arithmetic intensity and the roofline
// Build: make 04_roofline
//
// The roofline in one function: attainable throughput is the smaller of the peak compute rate and the
// memory bandwidth times the arithmetic intensity (operations per byte moved). The GPU below is a model
// with typical orders of magnitude, not a measurement: put the numbers of your own device in it.
#include <algorithm>
#include <iomanip>
#include <iostream>

// roofline: a kernel is capped by compute or by memory bandwidth
// intensity = arithmetic operations per byte moved from memory
double attainable(double peak, double bandwidth, double intensity) {
    return std::min(peak, bandwidth * intensity);      // ops per second
}
// parallel sum: 1 add per 8 bytes loaded = 0.125 ops per byte
// model GPU: 1e13 ops/s, 5e11 bytes/s: the ridge is 20 ops per byte
// 0.125 is far left of the ridge: memory bound, the ALUs mostly wait

struct KernelShape { const char* name; double ops; double bytes; };

int main() {
    const double peak = 1e13;                    // model: 10 trillion operations per second
    const double bandwidth = 5e11;               // model: 500 GB per second between the chip and VRAM
    const double ridge = peak / bandwidth;       // intensity where the two limits meet

    const KernelShape kernels[] = {
        {"parallel sum (1 add per 2 floats loaded)", 1.0, 8.0},
        {"3x3 filter, untiled (17 ops per 9 floats)", 17.0, 36.0},
        {"3x3 filter, tiled (each float loaded once)", 17.0, 4.0},
        {"matrix multiply n=1024, full reuse (n/4)", 256.0, 1.0},
    };

    std::cout << "model GPU: peak " << peak << " ops/s, bandwidth " << bandwidth << " bytes/s, ridge at "
              << ridge << " ops per byte\n\n";
    std::cout << std::fixed << std::setprecision(3);
    for (const KernelShape& k : kernels) {
        double intensity = k.ops / k.bytes;
        double ops_per_s = attainable(peak, bandwidth, intensity);
        std::cout << "  " << k.name << "\n    intensity " << intensity << " ops/byte, attainable "
                  << 100.0 * ops_per_s / peak << "% of peak, "
                  << (intensity < ridge ? "memory bound" : "compute bound") << "\n";
    }
    std::cout << "\nreuse raises intensity: the same bytes feed more arithmetic, so the kernel climbs the roof\n";

    // the two ends of the list must land on the two sides of the ridge
    bool ok = attainable(peak, bandwidth, 0.125) < peak && attainable(peak, bandwidth, 256.0) == peak;
    return ok ? 0 : 1;
}
