// Accelerators in 5 Minutes: Why the CPU Asks for Help - slide 5: the timeline and the shares
// Build: make 05_timeline
//
// A model, not a measurement: no device is touched. The numbers are typical orders of magnitude,
// edit them and run again.
#include <cstdio>

// the model of slide 4
struct Stage { const char* name; const char* cost; double us; };

static const Stage request[] = {
    {"host prepare", "orchestration",  20.0},  // CPU fills the buffer
    {"copy in",      "data movement", 400.0},  // PCIe crossing 1
    {"launch",       "orchestration",  10.0},  // queue the work
    {"compute",      "compute",       150.0},  // the device works
    {"copy out",     "data movement", 400.0},  // PCIe crossing 2
};
static const double cpu_only_us = 3000.0;      // same work, no offload

// The same request for another input size. Fixed costs stay (prepare, launch, 10 us to set up each copy),
// the rest scales with the megabytes. At 8 MB it gives the numbers of the slide.
static double offload_us(double mb) { return 20.0 + 10.0 + 2.0 * (10.0 + 48.75 * mb) + 18.75 * mb; }
static double cpu_us(double mb) { return 375.0 * mb; }

int main() {
    std::printf("timeline of one offloaded request (typical values, not measured)\n\n");
    std::printf("   start      stage         share  kind of cost\n");

    double total = 0.0, at = 0.0;
    for (const Stage& s : request) total += s.us;        // 980 us
    for (const Stage& s : request) {                     // the timeline
        std::printf("%6.0f us  %-13s %5.1f%%  %s\n",
                    at, s.name, 100.0 * s.us / total, s.cost);
        at += s.us;                                      // next start
    }
    std::printf("device compute: %.0fx\n", cpu_only_us / 150.0);  // 20x
    std::printf("whole request:  %.1fx\n", cpu_only_us / total);  // 3.1x

    std::printf("\nshrink the job: the fixed costs stay, the compute saving shrinks\n\n");
    std::printf("  %10s %12s %12s  %s\n", "input MB", "offload us", "CPU only us", "winner");
    const double sizes_mb[] = {0.01, 0.05, 0.25, 1.0, 8.0, 64.0};
    for (double mb : sizes_mb) {
        const double off = offload_us(mb);
        const double cpu = cpu_us(mb);
        std::printf("  %10.2f %12.1f %12.1f  %s\n", mb, off, cpu, off < cpu ? "offload" : "CPU alone");
    }
    std::printf("\nthe question is never how fast the device is, but how fast the request is, end to end\n");
    return 0;
}
