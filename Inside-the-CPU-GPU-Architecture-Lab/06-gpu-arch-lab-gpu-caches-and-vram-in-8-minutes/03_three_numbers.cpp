// GPU Caches and VRAM in 8 Minutes - slide 3: capacity, bandwidth and latency
// Build: make 03_three_numbers
//
// A model, not a measurement: typical orders of magnitude, so the three numbers can be told apart.
#include <iomanip>
#include <iostream>

// one trip to VRAM = latency + bytes / bandwidth (typical values)
double transfer_ns(double bytes) {
    const double latency_ns = 100.0;     // paid once per transaction
    const double bytes_per_ns = 500.0;   // 500 GB per second
    return latency_ns + bytes / bytes_per_ns;
}
// one 64 B line:   100.1 ns, almost all of it latency
// 1 MiB at once:   about 2.2 microseconds, almost all bandwidth
// 1 MiB as 16384 separate lines: about 1.6 ms, 750 times slower

static void row(const char* what, double trips, double bytes_per_trip) {
    double total = trips * transfer_ns(bytes_per_trip);
    double latency_share = 100.0 * (trips * 100.0) / total;
    std::cout << std::left << std::setw(34) << what << std::right << std::fixed << std::setprecision(1)
              << std::setw(14) << total << " ns" << std::setw(9) << latency_share << " % latency\n";
}

int main() {
    const double MiB = 1024.0 * 1024.0;
    std::cout << "model: 100 ns per trip, 500 GB per second (typical orders of magnitude, not a measurement)\n\n";
    row("one 64 B line", 1.0, 64.0);
    row("1 MiB in one transaction", 1.0, MiB);
    row("1 MiB as 16384 separate lines", MiB / 64.0, 64.0);
    row("1 GiB in one transaction", 1.0, 1024.0 * MiB);

    double ratio = (MiB / 64.0) * transfer_ns(64.0) / transfer_ns(MiB);
    std::cout << "\nsame bytes, many small trips against one big trip: " << std::setprecision(0) << ratio
              << " times slower in the model\n"
              << "real hardware overlaps trips, so the gap is smaller; the direction holds\n"
              << "capacity does not appear in the formula at all: it only says whether the data fits\n";
    return 0;
}
