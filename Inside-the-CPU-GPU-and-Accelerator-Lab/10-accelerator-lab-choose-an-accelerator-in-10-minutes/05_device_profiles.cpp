// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 5: the scorecard: eight criteria
// Build: make 05_device_profiles
#include <array>
#include <cstddef>
#include <cstdio>

// Episode 2 traits plus Cost and Risk, 1 (weak) to 5 (strong).
enum Trait { Prog, Determ, Thru, Prec, Power, Eco, Cost, Risk,
             kTraits };
struct Device { const char* name; std::array<int, kTraits> trait; };
constexpr std::array<Device, 6> kDevices{{
    //           Prog Determ Thru Prec Power Eco Cost Risk
    {"CPU",      {5,  3,     2,   5,   2,    5,  5,   5}},
    {"GPU",      {4,  2,     5,   4,   3,    5,  3,   4}},
    {"FPGA",     {2,  5,     4,   5,   4,    2,  2,   2}},
    {"SmartNIC", {3,  4,     4,   2,   4,    3,  3,   3}},
    {"DPU",      {4,  3,     4,   3,   3,    3,  2,   3}},
    {"TPU",      {2,  3,     5,   2,   5,    3,  2,   2}}}};

constexpr std::array<const char*, kTraits> kTraitNames{
    "programmability", "determinism", "throughput", "precision flexibility",
    "power efficiency", "ecosystem", "cost (5 is cheap)", "delivery risk (5 is safe)"};

int main() {
    std::printf("device profiles, 1 weak to 5 strong: general and fair, not a benchmark\n\n");
    std::printf("%-27s", "trait");
    for (const Device& d : kDevices) std::printf("%9s", d.name);
    std::printf("   best\n");
    for (std::size_t t = 0; t < kTraits; ++t) {
        std::printf("%-27s", kTraitNames[t]);
        std::size_t best = 0;
        for (std::size_t d = 0; d < kDevices.size(); ++d) {
            std::printf("%9d", kDevices[d].trait[t]);
            if (kDevices[d].trait[t] > kDevices[best].trait[t]) best = d;   // ties keep the table order
        }
        std::printf("   %s\n", kDevices[best].name);
    }

    // No device leads everywhere: that is why the weights of the workload decide, not the table.
    std::printf("\nunweighted totals (every trait counted the same, which no real workload does)\n");
    for (const Device& d : kDevices) {
        int total = 0;
        for (std::size_t t = 0; t < kTraits; ++t) total += d.trait[t];
        std::printf("  %-9s %2d of %d\n", d.name, total, 5 * static_cast<int>(kTraits));
    }
    std::printf("Cost and Risk are new in this episode: the CPU scores 5 on both, the FPGA and the TPU 2.\n");
    return 0;
}
