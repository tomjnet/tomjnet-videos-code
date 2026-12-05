// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 4: when the cpu is the right answer
// Build: make 04_cpu_first
#include <array>
#include <cstdio>

// Offload pays only when the saved compute beats the round trip.
// Small message, tight budget: the CPU often wins by default.
bool cpu_is_enough(double cpu_us, double dev_us, double trip_us,
                   double budget_us) {
    if (cpu_us <= budget_us && cpu_us <= dev_us + trip_us) {
        return true;   // no PCIe crossing, no second toolchain
    }
    return false;      // now the scorecard is worth the effort
}

// Typical orders of magnitude, not measurements. trip_us is what the data pays to reach the device
// and come back: a lookaside device (GPU) pays PCIe twice plus a kernel launch, an inline device
// (FPGA, SmartNIC) sits on the wire where the data already passes, so its trip is about zero.
struct Case {
    const char* what;
    double cpu_us;
    double dev_us;
    double trip_us;
    double budget_us;
};
constexpr std::array<Case, 5> kCases{{
    {"feed message decode, median, GPU lookaside",        2.0,      0.2,     40.0,      50.0},
    {"4 KB JSON parse, branchy, GPU lookaside",          15.0,      5.0,     60.0,    1000.0},
    {"feed decode, p99 under a burst, FPGA inline",      60.0,      1.0,      0.0,      50.0},
    {"packet filter at line rate, SmartNIC inline",       1.5,      0.3,      0.0,       1.0},
    {"1 GB matrix multiply, GPU lookaside",         2000000.0,  20000.0, 200000.0, 1000000.0},
}};

int main() {
    std::printf("%-46s %10s %10s %10s %10s  %s\n", "case (typical us, not measured)", "cpu", "device", "trip",
                "budget", "verdict");
    int cpu_wins = 0;
    for (const Case& c : kCases) {
        const bool enough = cpu_is_enough(c.cpu_us, c.dev_us, c.trip_us, c.budget_us);
        std::printf("%-46s %10.1f %10.1f %10.1f %10.1f  %s\n", c.what, c.cpu_us, c.dev_us, c.trip_us, c.budget_us,
                    enough ? "stay on the CPU" : "open the scorecard");
        if (enough) ++cpu_wins;
    }
    std::printf("\n%d of %d cases stay on the CPU: small data and branchy code lose more on the trip than they save.\n",
                cpu_wins, static_cast<int>(kCases.size()));
    std::printf("the feed handler leaves the CPU for its tail, not its median: 2 us is fine, 60 us at p99 is not,\n");
    std::printf("and an inline device pays no round trip, so the usual argument against offload does not apply.\n");
    return 0;
}
