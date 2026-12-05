// PCIe and the GPU Boundary in 7 Minutes - slide 4: the link as a model
// Build: make 04_link_model
//
// A model, not a driver: one PCIe crossing costs a fixed setup plus bytes over bandwidth, and a pageable
// buffer pays one more pass over the data (the staging copy). Every number is a typical order of
// magnitude, not a measurement: change the three parameters and read the table again.
#include <cstdio>

// ---- the slide ----
struct Link {                       // typical values, not measurements
    double setup_us = 20.0;         // driver call plus DMA setup
    double gb_per_s = 32.0;         // PCIe 4.0 x16: 16 lanes, 2 each
    double staging_gb_per_s = 10.0; // pageable only: CPU copy to pinned
};

double copy_ms(const Link& l, double bytes, bool pinned) {
    double ms = l.setup_us / 1e3 + bytes / (l.gb_per_s * 1e9) * 1e3;
    if (!pinned) ms += bytes / (l.staging_gb_per_s * 1e9) * 1e3;
    return ms;                      // one PCIe crossing, either way
}
// ---- end of the slide ----

int main() {
    Link pcie;
    std::printf("link model: setup %.0f us, %.0f GB/s, staging copy %.0f GB/s (typical, not measured)\n\n",
                pcie.setup_us, pcie.gb_per_s, pcie.staging_gb_per_s);
    std::printf("%12s %12s %14s %10s %12s\n", "bytes", "pinned ms", "pageable ms", "ratio", "setup share");

    const double sizes[] = {4096.0, 65536.0, 1048576.0, 16777216.0, 268435456.0};
    for (double bytes : sizes) {
        double pinned = copy_ms(pcie, bytes, true);
        double pageable = copy_ms(pcie, bytes, false);
        double setup_share = pcie.setup_us / 1e3 / pinned;      // the constant against the slope
        std::printf("%12.0f %12.4f %14.4f %9.2fx %11.0f%%\n", bytes, pinned, pageable, pageable / pinned,
                    100 * setup_share);
    }

    // where the constant and the slope cost the same: below it a copy is latency, above it bandwidth
    double break_even_bytes = pcie.setup_us / 1e6 * pcie.gb_per_s * 1e9;
    std::printf("\nsetup equals bytes over bandwidth at %.0f bytes (about %.0f KiB)\n", break_even_bytes,
                break_even_bytes / 1024.0);
    std::printf("small copies are all constant, large copies are all slope\n");
    return 0;
}
