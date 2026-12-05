// PCIe, DMA and the Cost of Offload in 9 Minutes - slide 9: sweep the size, find the break even
// Build: make 09_break_even
//
// A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
// edit them and run again. This is the calculator of the episode: every parameter is on top.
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
constexpr Work kWorks[] = {{"heavy work (risk math)", 20.0, 0.5, 8.0, 4.0},
                           {"light work (vector add)", 0.5, 0.05, 8.0, 4.0}};

// slide 7: one PCIe crossing
double transfer_ns(double bytes, const Link& link, bool pinned) {
    double wire = bytes / link.gb_per_s;
    double staging = pinned ? 0.0 : bytes / kHostCopyGBs;
    return kDmaSetupNs + staging + wire;
}

// slide 8: the offload end to end, and the CPU
double offload_ns(const Work& w, double n, const Link& l, bool pinned) {
    double pack    = n * w.in_b * kPackNsPerByte;
    double in      = transfer_ns(n * w.in_b, l, pinned);
    double compute = n * w.dev_ns;
    double out     = transfer_ns(n * w.out_b, l, pinned);
    return pack + in + kQueueNs + kLaunchNs + compute + out;
}
double cpu_ns(const Work& w, double n) { return n * w.cpu_ns; }

// what one more item costs on the device side with pinned buffers: compute, pack and both crossings
static double per_item_ns(const Work& w, const Link& l) {
    return w.dev_ns + w.in_b * kPackNsPerByte + (w.in_b + w.out_b) / l.gb_per_s;
}

static void print_row(double n, double cpu, double dev, const char* winner) {
    std::printf("  n = %10.0f   cpu %12.2f us   device %12.2f us   %s\n", n, cpu / 1e3, dev / 1e3, winner);
}

// returns false when the sweep and the closed form disagree
static bool sweep(const Work& w, const Link& link) {
    std::printf("%s on %s\n", w.name, link.name);
    double first_win = -1.0;                    // first row the device wins, for the self check
    double last_loss = 0.0;                     // last row the CPU wins before that

    // sweep the size: print both times, mark who wins the row
    for (double n = 64; n <= 16'777'216; n *= 4) {
        double cpu = cpu_ns(w, n), dev = offload_ns(w, n, link, true);
        print_row(n, cpu, dev, dev < cpu ? "device" : "cpu");
        if (dev < cpu && first_win < 0.0) first_win = n;
        if (dev >= cpu) last_loss = n;
    }
    // closed form: fixed costs over the gain per item, 2 PCIe crossings
    double fixed = 2 * kDmaSetupNs + kQueueNs + kLaunchNs;
    double gain  = w.cpu_ns - per_item_ns(w, link);  // <= 0: never
    double break_even = gain > 0 ? fixed / gain : -1.0;

    if (break_even < 0.0) {
        std::printf("  break even: never. One more item costs %.4f ns on the device side and %.4f ns on the CPU.\n\n",
                    per_item_ns(w, link), w.cpu_ns);
        return first_win < 0.0;                 // the sweep must not have found a win either
    }
    std::printf("  break even: %.0f items (%.0f ns fixed / %.4f ns gained per item); speedup limit %.1fx\n\n",
                break_even, fixed, gain, w.cpu_ns / per_item_ns(w, link));
    if (first_win < 0.0) return break_even > 16'777'216.0;   // beyond the sweep
    return last_loss <= break_even && break_even <= first_win;
}

int main() {
    bool ok = true;
    for (const Work& w : kWorks)
        for (const Link& link : kLinks)
            ok = sweep(w, link) && ok;

    std::printf("heavy work: the fixed 17 us decide, every generation breaks even near 900 items\n");
    std::printf("light work: the link decides, and on Gen 3 moving an item costs more than computing it\n");
    std::printf("self check (sweep and closed form agree): %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
