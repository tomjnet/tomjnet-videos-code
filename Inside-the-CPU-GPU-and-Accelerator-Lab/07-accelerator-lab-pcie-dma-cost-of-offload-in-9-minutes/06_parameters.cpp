// PCIe, DMA and the Cost of Offload in 9 Minutes - slide 6: every parameter on top of the file
// Build: make 06_parameters
//
// A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
// edit them and run again.
#include <cstdio>

// every parameter on top: typical orders of magnitude, edit them
struct Link { const char* name; double gb_per_s; };  // x16, one way
constexpr Link kLinks[] = {{"PCIe Gen 3 x16", 16.0},
                           {"PCIe Gen 4 x16", 32.0},
                           {"PCIe Gen 5 x16", 64.0}};
constexpr double kDmaSetupNs    = 1'000.0;   // per transfer: doorbell
constexpr double kQueueNs       = 5'000.0;   // wait behind other work
constexpr double kLaunchNs      = 10'000.0;  // kernel launch, driver
constexpr double kHostCopyGBs   = 10.0;      // pageable to pinned copy
constexpr double kPackNsPerByte = 0.0;       // serialization: 0 if flat
// one workload: cost per item on each side, bytes per item each way
struct Work { const char* name; double cpu_ns, dev_ns, in_b, out_b; };

// the two workloads every sample of this folder uses
constexpr Work kWorks[] = {{"heavy work (risk math)", 20.0, 0.5, 8.0, 4.0},
                           {"light work (vector add)", 0.5, 0.05, 8.0, 4.0}};

int main() {
    std::printf("links (x16, one way, typical usable bandwidth)\n");
    for (const Link& l : kLinks)
        std::printf("  %-16s %5.1f GB/s  = %4.1f GB/s per lane, %7.4f ns per byte\n",
                    l.name, l.gb_per_s, l.gb_per_s / 16.0, 1.0 / l.gb_per_s);

    std::printf("\nfixed costs, paid once per request even for one item\n");
    std::printf("  DMA setup   %8.0f ns  per transfer, so twice per request\n", kDmaSetupNs);
    std::printf("  queue wait  %8.0f ns\n", kQueueNs);
    std::printf("  launch      %8.0f ns\n", kLaunchNs);
    const double fixed = 2 * kDmaSetupNs + kQueueNs + kLaunchNs;
    std::printf("  total       %8.0f ns  = %.0f us before the first useful byte\n", fixed, fixed / 1000.0);

    std::printf("\ncosts per byte on the host\n");
    std::printf("  staging copy of pageable memory: %5.1f GB/s = %.3f ns per byte\n", kHostCopyGBs,
                1.0 / kHostCopyGBs);
    std::printf("  pack (serialization):            %.3f ns per byte (0: the data is already a flat array)\n",
                kPackNsPerByte);

    std::printf("\nworkloads: ns per item on each side, bytes per item each way\n");
    for (const Work& w : kWorks) {
        std::printf("  %-24s cpu %5.2f ns  device %5.2f ns  in %2.0f B  out %2.0f B\n",
                    w.name, w.cpu_ns, w.dev_ns, w.in_b, w.out_b);
        for (const Link& l : kLinks) {
            const double moved = (w.in_b + w.out_b) / l.gb_per_s;   // both crossings, per item
            std::printf("      %-16s moving one item costs %6.4f ns: %s\n", l.name, moved,
                        moved + w.dev_ns < w.cpu_ns ? "cheaper than the CPU loop, a break even exists"
                                                    : "dearer than computing it on the CPU: never pays");
        }
    }
    std::printf("\nNone of these are measurements. Replace them with the numbers of your own parts.\n");
    return 0;
}
