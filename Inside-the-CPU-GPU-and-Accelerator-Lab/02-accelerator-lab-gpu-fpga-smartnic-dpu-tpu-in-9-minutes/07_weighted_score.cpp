// GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 7: the weighted score
// Build: make 07_weighted_score
#include <array>
#include <cstddef>
#include <cstdio>

// The tables of slides 5 and 6.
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

// Weights: what the workload cares about. Each row adds up to 100.
struct Workload {
    const char* name;
    std::array<int, kTraits> weight;  // Prog Determ Thru Prec Power Eco
    std::array<int, 6> fit;           // per device: 0 cannot run it
};
constexpr std::array<Workload, 4> kWorkloads{{
    {"image inference",  {10,  5, 35, 10, 20, 20}, {3, 5, 3, 0, 1, 5}},
    {"packet filtering", {10, 30, 30,  0, 15, 15}, {3, 1, 5, 5, 5, 0}},
    {"risk calculation", {25,  5, 25, 25,  5, 15}, {4, 5, 3, 0, 1, 1}},
    {"compression",      {20, 10, 30,  5, 20, 15}, {4, 3, 4, 2, 4, 0}},
}};

// Score 0 to 100: weighted traits, gated by the fit.
// Six multiplies per device: the cost is thinking, not compute.
int score(const Device& d, const Workload& w, std::size_t device) {
    int base = 0;                          // at most 100 * 5 = 500
    for (std::size_t t = 0; t < kTraits; ++t) {
        base += w.weight[t] * d.trait[t];
    }
    return base * w.fit[device] / 25;      // fit 0 erases the device
}

int main() {
    // Packet filtering shows why the fit gates the sum: look at the TPU row.
    const Workload& w = kWorkloads[1];
    std::printf("%s\n  %-9s %5s %4s %6s\n", w.name, "device", "base", "fit", "score");
    std::array<int, 6> bases{};
    for (std::size_t d = 0; d < kDevices.size(); ++d) {
        for (std::size_t t = 0; t < kTraits; ++t) bases[d] += w.weight[t] * kDevices[d].trait[t];
        std::printf("  %-9s %5d %4d %6d\n", kDevices[d].name, bases[d], w.fit[d], score(kDevices[d], w, d));
    }
    std::printf("\nwithout the fit, the TPU (base %d) would tie the FPGA (base %d) for packets.\n",
                bases[5], bases[2]);

    // The scale: a perfect device with a perfect fit scores exactly 100.
    const Device perfect{"perfect", {5, 5, 5, 5, 5, 5}};
    const Workload any{"any", {10, 30, 30, 0, 15, 15}, {5, 5, 5, 5, 5, 5}};
    int top = score(perfect, any, 0);
    std::printf("perfect device, fit 5: %d. Same device, fit 0: %d.\n", top,
                score(perfect, Workload{"none", any.weight, {0, 0, 0, 0, 0, 0}}, 0));
    return top == 100 ? 0 : 1;
}
