// PCIe, DMA and the Cost of Offload in 9 Minutes - slide 10: overlap and serialization
// Build: make 10_overlap
//
// A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
// edit them and run again.
#include <algorithm>
#include <cstdio>
#include <initializer_list>

struct Link { const char* name; double gb_per_s; };  // x16, one way
constexpr Link kLinks[] = {{"PCIe Gen 3 x16", 16.0},
                           {"PCIe Gen 4 x16", 32.0},
                           {"PCIe Gen 5 x16", 64.0}};
constexpr double kDmaSetupNs = 1'000.0;   // per transfer: doorbell
constexpr double kQueueNs    = 5'000.0;   // wait behind other work
constexpr double kLaunchNs   = 10'000.0;  // kernel launch, driver
struct Work { const char* name; double cpu_ns, dev_ns, in_b, out_b; };
constexpr Work kWorks[] = {{"heavy work (risk math)", 20.0, 0.5, 8.0, 4.0},
                           {"light work (vector add)", 0.5, 0.05, 8.0, 4.0}};

// k chunks, one stage at a time: every chunk pays all three stages
double serial_ns(double in, double comp, double out, int k) {
    return k * (in + comp + out);
}
// overlap: PCIe is full duplex and the copy engines run DMA while
// the cores compute, so after chunk 1 the slowest stage sets the pace
double overlapped_ns(double in, double comp, double out, int k) {
    double slowest = std::max({in, comp, out});
    return (in + comp + out) + (k - 1) * slowest;
}
// best case, three equal stages: close to 3 times faster, never more

// break even size with pinned buffers and a pack cost per byte; -1: never
static double break_even(const Work& w, const Link& l, double pack_ns_per_byte) {
    const double fixed = 2 * kDmaSetupNs + kQueueNs + kLaunchNs;
    const double per_item = w.dev_ns + w.in_b * pack_ns_per_byte + (w.in_b + w.out_b) / l.gb_per_s;
    const double gain = w.cpu_ns - per_item;
    return gain > 0 ? fixed / gain : -1.0;
}

static void print_break_even(double n) {
    if (n < 0.0) std::printf(" %12s", "never");
    else std::printf(" %12.0f", n);
}

int main() {
    // 1. overlap: 16 million items of the heavy work on Gen 4, pinned buffers, in 16 chunks
    const Work& w = kWorks[0];
    const Link& link = kLinks[1];
    const int k = 16;
    const double chunk = 16'777'216.0 / k;
    const double in = kDmaSetupNs + chunk * w.in_b / link.gb_per_s;       // DMA in, one chunk
    const double comp = kLaunchNs + chunk * w.dev_ns;                     // launch plus compute, one chunk
    const double out = kDmaSetupNs + chunk * w.out_b / link.gb_per_s;     // DMA out, one chunk
    const double serial = serial_ns(in, comp, out, k);
    const double overlapped = overlapped_ns(in, comp, out, k);
    std::printf("%s on %s, %d chunks of %.0f items\n", w.name, link.name, k, chunk);
    std::printf("  one chunk: in %.1f us, compute %.1f us, out %.1f us\n", in / 1e3, comp / 1e3, out / 1e3);
    std::printf("  one stage at a time: %10.2f ms\n", serial / 1e6);
    std::printf("  overlapped:          %10.2f ms   %.2f times faster\n", overlapped / 1e6, serial / overlapped);

    // the bound: three equal stages approach 3 times, a lopsided pipeline gains little
    bool ok = overlapped <= serial;
    std::printf("\nthree equal stages of 100 us, by chunk count\n");
    for (int chunks : {1, 2, 4, 16, 256}) {
        const double s = serial_ns(100e3, 100e3, 100e3, chunks);
        const double o = overlapped_ns(100e3, 100e3, 100e3, chunks);
        std::printf("  k = %3d: %.2f times faster\n", chunks, s / o);
        ok = ok && s / o < 3.0 + 1e-9 && o <= s;
    }
    const double lop_s = serial_ns(10e3, 500e3, 10e3, 16), lop_o = overlapped_ns(10e3, 500e3, 10e3, 16);
    std::printf("  lopsided (10, 500, 10 us), k = 16: %.2f times faster: the slowest stage sets the pace\n",
                lop_s / lop_o);

    // 2. serialization: the same break even table with a pack cost per input byte
    std::printf("\nbreak even size in items, by pack cost per byte (0.1 ns per byte is a 10 GB/s pack loop)\n");
    std::printf("  %-24s %-6s %12s %12s %12s\n", "workload", "pack", "Gen 3", "Gen 4", "Gen 5");
    for (const Work& work : kWorks) {
        for (double pack : {0.0, 0.1}) {
            std::printf("  %-24s %-6.1f", work.name, pack);
            for (const Link& l : kLinks) print_break_even(break_even(work, l, pack));
            std::printf("\n");
        }
    }
    // the claim of the slide: with packing, the light work never pays off on any link
    for (const Link& l : kLinks) ok = ok && break_even(kWorks[1], l, 0.1) < 0.0;

    std::printf("\noverlap needs pinned memory (only DMA runs without the CPU); packing is pure host time\n");
    std::printf("self check (overlap bounded by 3 times, packed light work never pays): %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
