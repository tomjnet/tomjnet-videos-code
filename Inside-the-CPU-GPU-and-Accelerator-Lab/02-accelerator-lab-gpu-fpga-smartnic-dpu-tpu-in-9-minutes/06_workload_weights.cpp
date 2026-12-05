// GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 6: four workloads, four sets of weights
// Build: make 06_workload_weights
#include <array>
#include <cstddef>
#include <cstdio>

// The device table of slide 5.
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

int main() {
    int bad_rows = 0;
    std::printf("%-17s Prog Determ Thru Prec Power Eco  sum\n", "workload");
    for (const Workload& w : kWorkloads) {
        int sum = 0;
        std::printf("%-17s", w.name);
        for (std::size_t t = 0; t < kTraits; ++t) {
            std::printf(" %4d", w.weight[t]);
            sum += w.weight[t];
        }
        std::printf("  %3d\n", sum);
        if (sum != 100) ++bad_rows;          // the score of slide 7 relies on it
    }

    // The fit: which devices can run the workload at all.
    std::printf("\nfit per device (0 cannot run it, 5 built for it):\n%-17s", "");
    for (const Device& d : kDevices) std::printf(" %-8s", d.name);
    std::printf("\n");
    for (const Workload& w : kWorkloads) {
        std::printf("%-17s", w.name);
        for (std::size_t d = 0; d < kDevices.size(); ++d) std::printf(" %-8d", w.fit[d]);
        std::printf("\n");
    }
    for (const Workload& w : kWorkloads) {
        for (std::size_t d = 0; d < kDevices.size(); ++d) {
            if (w.fit[d] == 0) std::printf("  out before any score: %s for %s\n", kDevices[d].name, w.name);
        }
    }

    if (bad_rows != 0) {
        std::printf("\n%d rows do not add up to 100: fix the weights\n", bad_rows);
        return 1;
    }
    std::printf("\nevery row adds up to 100. The weights are yours: edit them and rebuild.\n");
    return 0;
}
