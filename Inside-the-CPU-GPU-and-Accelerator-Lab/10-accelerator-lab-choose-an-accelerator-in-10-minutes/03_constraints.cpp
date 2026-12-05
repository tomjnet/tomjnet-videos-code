// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 3: constraints before devices
// Build: make 03_constraints
#include <array>
#include <cstdio>

// Hard constraints first: a device that misses one is out.
struct Constraints {
    double p99_budget_us;     // end to end, wire to order
    double msgs_per_sec;      // the peak burst, not the average
    double power_watts;       // per server slot
    int    team_months;       // experience with the toolchain
    int    months_to_market;  // before the first production day
    bool   need_counters;     // observability: per stage timestamps
};
// Market data feed handler: 50 us at p99, 2 million msgs per sec.
constexpr Constraints kFeed{50.0, 2.0e6, 150.0, 6, 9, true};

// What a candidate typically brings. Orders of magnitude, not measurements: replace them with
// the numbers of the parts you can really buy.
struct Candidate {
    const char* name;
    double p99_floor_us;   // best p99 this class of device typically reaches for one small message
    double watts;          // typical board or socket power
    int    ramp_months;    // months until a new team ships on its toolchain
    bool   has_counters;   // per stage timestamps and drop counters
};
constexpr std::array<Candidate, 6> kCandidates{{
    {"CPU",        20.0, 120.0,  1, true},    // kernel bypass on pinned cores
    {"GPU",       200.0, 300.0,  3, true},    // lookaside: PCIe round trip plus kernel launch plus batch
    {"FPGA",        5.0,  60.0,  8, true},    // inline on the wire, fixed pipeline depth
    {"SmartNIC",   15.0,  75.0,  4, true},    // inline match and action
    {"DPU",        60.0, 100.0,  4, true},    // ARM cores on the card: flexible, not deterministic
    {"TPU",      1000.0, 200.0,  6, false},   // tensor batches behind a compiler owned stack
}};

// Every hard constraint is a yes or no question. The first "no" removes the device.
static const char* first_miss(const Candidate& d, const Constraints& c) {
    if (d.p99_floor_us > c.p99_budget_us)   return "misses the p99 budget";
    if (d.watts > c.power_watts)            return "exceeds the power per slot";
    if (d.ramp_months > c.months_to_market) return "cannot ship in time";
    if (c.need_counters && !d.has_counters) return "cannot be observed";
    return nullptr;
}

int main() {
    std::printf("constraints of the market data feed handler\n");
    std::printf("  p99 budget        %8.1f us, wire to order\n", kFeed.p99_budget_us);
    std::printf("  peak burst        %8.0f msgs per second\n", kFeed.msgs_per_sec);
    std::printf("  power per slot    %8.1f W\n", kFeed.power_watts);
    std::printf("  team experience   %8d months with the toolchain\n", kFeed.team_months);
    std::printf("  time to market    %8d months\n", kFeed.months_to_market);
    std::printf("  needs counters    %8s\n", kFeed.need_counters ? "yes" : "no");

    // The burst sets the pace: one message may use this much time before the queue starts to grow.
    const double ns_per_msg = 1.0e9 / kFeed.msgs_per_sec;
    std::printf("\nat the peak one message arrives every %.0f ns: a stage slower than that needs a queue,\n", ns_per_msg);
    std::printf("and a queue is latency (episode 8).\n");

    std::printf("\nhard gate, typical numbers per device class (not measurements)\n");
    int survivors = 0;
    for (const Candidate& d : kCandidates) {
        const char* miss = first_miss(d, kFeed);
        std::printf("  %-9s p99 floor %7.1f us  %5.0f W  ramp %2d months  %s%s\n", d.name, d.p99_floor_us,
                    d.watts, d.ramp_months, miss ? "OUT: " : "in", miss ? miss : "");
        if (!miss) ++survivors;
    }
    std::printf("%d of %d devices survive the hard constraints; the fit gate of slide 6 sinks the others.\n", survivors,
                static_cast<int>(kCandidates.size()));
    return 0;
}
