// PCIe, DMA and the Cost of Offload in 9 Minutes - slide 8: offload time against cpu time
// Build: make 08_offload_time
//
// A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
// edit them and run again.
#include <cmath>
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

// slide 7: one PCIe crossing
double transfer_ns(double bytes, const Link& link, bool pinned) {
    double wire = bytes / link.gb_per_s;
    double staging = pinned ? 0.0 : bytes / kHostCopyGBs;
    return kDmaSetupNs + staging + wire;
}

// total = pack + transfer in + queue + launch + compute + transfer out
double offload_ns(const Work& w, double n, const Link& l, bool pinned) {
    double pack    = n * w.in_b * kPackNsPerByte;       // serialization
    double in      = transfer_ns(n * w.in_b, l, pinned);   // crossing 1
    double compute = n * w.dev_ns;                      // device cores
    double out     = transfer_ns(n * w.out_b, l, pinned);  // crossing 2
    return pack + in + kQueueNs + kLaunchNs + compute + out;
}
// the CPU pays none of that: no crossing, no queue, no launch
double cpu_ns(const Work& w, double n) { return n * w.cpu_ns; }

// the same six terms, one per line, with the share of each in the total
static bool breakdown(const Work& w, double n, const Link& l, bool pinned) {
    struct Term { const char* name; double ns; };
    const Term terms[] = {{"pack", n * w.in_b * kPackNsPerByte},
                          {"transfer in", transfer_ns(n * w.in_b, l, pinned)},
                          {"queue", kQueueNs},
                          {"launch", kLaunchNs},
                          {"compute", n * w.dev_ns},
                          {"transfer out", transfer_ns(n * w.out_b, l, pinned)}};
    const double total = offload_ns(w, n, l, pinned);
    const double cpu = cpu_ns(w, n);
    std::printf("%s, n = %.0f, %s, %s buffers\n", w.name, n, l.name, pinned ? "pinned" : "pageable");
    double sum = 0.0;
    for (const Term& t : terms) {
        sum += t.ns;
        std::printf("  %-13s %12.2f us  %5.1f %%\n", t.name, t.ns / 1e3, 100.0 * t.ns / total);
    }
    std::printf("  %-13s %12.2f us\n", "offload total", total / 1e3);
    std::printf("  %-13s %12.2f us   -> %s wins, %.1f times faster end to end\n\n", "cpu total", cpu / 1e3,
                total < cpu ? "the device" : "the CPU", total < cpu ? cpu / total : total / cpu);
    return std::fabs(sum - total) <= 1e-6 * total;        // the breakdown must add up to offload_ns
}

int main() {
    constexpr Work light{"light work (vector add)", 0.5, 0.05, 8.0, 4.0};
    constexpr Work heavy{"heavy work (risk math)", 20.0, 0.5, 8.0, 4.0};
    const Link& gen4 = kLinks[1];

    bool ok = true;
    ok = breakdown(light, 256.0, gen4, true) && ok;        // fixed costs are almost everything
    ok = breakdown(light, 1048576.0, gen4, true) && ok;    // the two transfers are the biggest pieces
    ok = breakdown(light, 1048576.0, gen4, false) && ok;   // pageable: the staging copy loses the race
    ok = breakdown(heavy, 1048576.0, gen4, true) && ok;    // a lot of work per byte: the device wins clearly

    std::printf("kernel time alone says the device is %.0f times faster on the light work;\n",
                light.cpu_ns / light.dev_ns);
    std::printf("end to end, with both crossings, the lines above tell a different story.\n");
    std::printf("self check (six terms add up to offload_ns): %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
