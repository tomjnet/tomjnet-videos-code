// Read a GPU Kernel Like Hardware in 10 Minutes - slide 11: question 6: host transfers
// Build: make 11_host_timeline
//
// The end to end timeline of the sum on a discrete GPU: upload over PCIe, kernel, download. Every rate
// is a typical order of magnitude, not a measurement: change them to the numbers of your own machine.
#include <initializer_list>
#include <iomanip>
#include <iostream>

static double seconds(double bytes, double gb_per_s, double latency_s) {
    return latency_s + bytes / (gb_per_s * 1e9);
}

int main() {
    std::cout << std::fixed << std::setprecision(3);
    std::cout << "floats        upload ms  kernel ms  download ms  GPU total ms  CPU in place ms  upload share\n";
    bool transfer_dominates = false;
    for (double n : {1e4, 1e6, 1e8}) {
        // model numbers, typical, not measured: latency + bytes / rate
        double bytes = 4.0 * n;                         // n floats to sum
        double up = seconds(bytes, 25.0, 10e-6);        // PCIe 4.0 x16 upload
        double kernel = seconds(2.0 * bytes, 500.0, 5e-6);   // VRAM bound
        double down = seconds(4.0, 25.0, 10e-6);        // one float back
        double cpu = seconds(bytes, 30.0, 0.0);         // host RAM, no PCIe
        // the sum alone never pays for the upload: keep the data on the GPU

        double total = up + kernel + down;
        std::cout << "  " << std::setw(10) << std::setprecision(0) << n << std::setprecision(3) << "  " << std::setw(9)
                  << up * 1e3 << "  " << std::setw(9) << kernel * 1e3 << "  " << std::setw(11) << down * 1e3 << "  "
                  << std::setw(12) << total * 1e3 << "  " << std::setw(15) << cpu * 1e3 << "  " << std::setw(10)
                  << std::setprecision(1) << 100.0 * up / total << "%\n" << std::setprecision(3);
        transfer_dominates = up > kernel && total > cpu;
    }
    std::cout << "\nsmall inputs pay the fixed latencies, large inputs pay the bus: either way the upload is the bill\n";
    std::cout << "when the data already lives in VRAM only the kernel column remains\n";
    return transfer_dominates ? 0 : 1;
}
