// PCIe, DMA and the Cost of Offload in 9 Minutes - slide 7: transfer time: one crossing
// Build: make 07_transfer_time
//
// A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
// edit them and run again.
#include <cstdio>

struct Link { const char* name; double gb_per_s; };  // x16, one way
constexpr Link kLinks[] = {{"PCIe Gen 3 x16", 16.0},
                           {"PCIe Gen 4 x16", 32.0},
                           {"PCIe Gen 5 x16", 64.0}};
constexpr double kDmaSetupNs  = 1'000.0;   // per transfer: doorbell
constexpr double kHostCopyGBs = 10.0;      // pageable to pinned copy

// one PCIe crossing: setup, optional staging copy, bytes on the wire
double transfer_ns(double bytes, const Link& link, bool pinned) {
    // bytes divided by GB per second is nanoseconds
    double wire = bytes / link.gb_per_s;
    // pageable buffer: the driver copies it into a pinned one first
    double staging = pinned ? 0.0 : bytes / kHostCopyGBs;
    return kDmaSetupNs + staging + wire;
}
// 1 GiB pinned: Gen 3 about 67 ms, Gen 4 about 34 ms, Gen 5 17 ms
// 1 GiB pageable: add about 107 ms of host copy on every generation

static void print_time(double ns) {
    if (ns < 1e3) std::printf("%9.1f ns", ns);
    else if (ns < 1e6) std::printf("%9.2f us", ns / 1e3);
    else std::printf("%9.2f ms", ns / 1e6);
}

int main() {
    struct Size { const char* name; double bytes; };
    constexpr Size sizes[] = {{"64 B", 64.0}, {"4 KiB", 4096.0}, {"1 MiB", 1048576.0}, {"1 GiB", 1073741824.0}};

    std::printf("%-16s %-8s %12s %12s   %s\n", "link", "size", "pinned", "pageable", "staging / wire");
    for (const Link& l : kLinks) {
        for (const Size& s : sizes) {
            const double pin = transfer_ns(s.bytes, l, true);
            const double page = transfer_ns(s.bytes, l, false);
            std::printf("%-16s %-8s ", l.name, s.name);
            print_time(pin);
            std::printf(" ");
            print_time(page);
            std::printf("   %.1fx\n", (page - pin) / (s.bytes / l.gb_per_s));
        }
    }
    std::printf("\nsmall transfers: the 1 us setup is the whole cost, the link generation does not matter\n");
    std::printf("large transfers: bandwidth is the whole cost, and a pageable buffer hides a second copy\n");

    // self check: the two comment lines of the slide
    const double gib = 1073741824.0;
    const double g3 = transfer_ns(gib, kLinks[0], true) / 1e6;
    const double extra = (transfer_ns(gib, kLinks[2], false) - transfer_ns(gib, kLinks[2], true)) / 1e6;
    const bool ok = g3 > 66.0 && g3 < 68.0 && extra > 106.0 && extra < 108.0;
    std::printf("\nself check (1 GiB: about 67 ms on Gen 3, about 107 ms more when pageable): %s\n",
                ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
