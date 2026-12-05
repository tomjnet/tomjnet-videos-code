// GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 5: the devices as data
// Build: make 05_device_profiles
#include <array>
#include <cstddef>
#include <cstdio>

// Six traits, scored 1 (weak) to 5 (strong). General, not a benchmark.
enum Trait { Prog, Determ, Thru, Prec, Power, Eco, kTraits };
struct Device { const char* name; std::array<int, kTraits> trait; };
constexpr std::array<Device, 6> kDevices{{
    //            Prog Determ Thru Prec Power Eco
    {"CPU",      {5,   3,     2,   5,   2,    5}},
    {"GPU",      {4,   2,     5,   4,   3,    5}},
    {"FPGA",     {2,   5,     4,   5,   4,    2}},
    {"SmartNIC", {3,   4,     4,   2,   4,    3}},
    {"DPU",      {4,   3,     4,   3,   3,    3}},
    {"TPU",      {2,   3,     5,   2,   5,    3}},
}};

static const char* const kTraitNames[kTraits] = {
    "programmability", "determinism", "throughput", "precision", "power", "ecosystem"};

int main() {
    // The matrix, one row per device, exactly as it sits in the source.
    std::printf("%-9s", "device");
    for (std::size_t t = 0; t < kTraits; ++t) std::printf(" %-15s", kTraitNames[t]);
    std::printf("\n");
    for (const Device& d : kDevices) {
        std::printf("%-9s", d.name);
        for (std::size_t t = 0; t < kTraits; ++t) std::printf(" %-15d", d.trait[t]);
        std::printf("\n");
    }

    // Who leads each trait: every class wins something, nobody wins everything.
    std::printf("\nstrongest per trait (score 5):\n");
    for (std::size_t t = 0; t < kTraits; ++t) {
        std::printf("  %-15s", kTraitNames[t]);
        for (const Device& d : kDevices) {
            if (d.trait[t] == 5) std::printf(" %s", d.name);
        }
        std::printf("\n");
    }

    // The price of specialization: the sum of a row is about the same for everyone.
    std::printf("\nsum of the six traits (the scores are typical, not a benchmark):\n");
    for (const Device& d : kDevices) {
        int sum = 0;
        for (int v : d.trait) sum += v;
        std::printf("  %-9s %2d of %d\n", d.name, sum, 5 * static_cast<int>(kTraits));
    }
    std::printf("\nindexes by name, never by number: kDevices[2].trait[Determ] = %d (%s)\n",
                kDevices[2].trait[Determ], kDevices[2].name);
    return 0;
}
