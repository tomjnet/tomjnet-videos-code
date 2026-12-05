// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 12: fallback paths and observability
// Build: make 12_fallback
#include <array>
#include <cstdio>

// The constraints of slide 3.
struct Constraints {
    double p99_budget_us;     // end to end, wire to order
    double msgs_per_sec;      // the peak burst, not the average
    double power_watts;       // per server slot
    int    team_months;       // experience with the toolchain
    int    months_to_market;  // before the first production day
    bool   need_counters;     // observability: per stage timestamps
};
constexpr Constraints kFeed{50.0, 2.0e6, 150.0, 6, 9, true};

// The runner up stays alive as the fallback path.
struct Health { bool link_up; double p99_us; long dropped; };
enum class Path { Device, CpuFallback };
Path choose(const Health& h, const Constraints& c) {
    if (!h.link_up)                  return Path::CpuFallback;
    if (h.dropped > 0)               return Path::CpuFallback;
    if (h.p99_us > c.p99_budget_us)  return Path::CpuFallback;
    return Path::Device;   // counters decide, not hope
}
// No counters on the device means no way to call choose():
// observability is a selection criterion, not an afterthought.

// One trading day as the counters of the device report it, one sample per interval. A model:
// the numbers are typical, the point is which counter trips the switch.
struct Tick { const char* what; Health health; };
constexpr std::array<Tick, 8> kDay{{
    {"market open, burst",            {true,  31.0, 0}},
    {"steady trading",                {true,  24.0, 0}},
    {"p99 drifts over the budget",    {true,  58.0, 0}},
    {"back inside the budget",        {true,  27.0, 0}},
    {"ring overflow, messages lost",  {true,  29.0, 412}},
    {"counters cleared after a fix",  {true,  26.0, 0}},
    {"bitstream reload, link down",   {false,  0.0, 0}},
    {"link restored",                 {true,  25.0, 0}},
}};

int main() {
    std::printf("p99 budget %.0f us (slide 3). FPGA path first, CPU feed handler as the fallback.\n\n",
                kFeed.p99_budget_us);
    std::printf("%-30s %5s %8s %8s   %s\n", "interval", "link", "p99 us", "dropped", "path");
    Path current = Path::Device;
    int switches = 0;
    int on_fallback = 0;
    for (const Tick& t : kDay) {
        const Path next = choose(t.health, kFeed);
        if (next != current) ++switches;
        if (next == Path::CpuFallback) ++on_fallback;
        std::printf("%-30s %5s %8.1f %8ld   %s%s\n", t.what, t.health.link_up ? "up" : "DOWN", t.health.p99_us,
                    t.health.dropped, next == Path::Device ? "device" : "CPU fallback",
                    next != current ? "   <- switch" : "");
        current = next;
    }
    std::printf("\n%d switches, %d of %d intervals on the fallback: slower, but no message was traded blind.\n",
                switches, on_fallback, static_cast<int>(kDay.size()));
    std::printf("every branch of choose() reads a counter, so a device without counters cannot have a fallback.\n");
    std::printf("run the switch in a drill: a fallback that was never exercised is only a hope.\n");
    return 0;
}
