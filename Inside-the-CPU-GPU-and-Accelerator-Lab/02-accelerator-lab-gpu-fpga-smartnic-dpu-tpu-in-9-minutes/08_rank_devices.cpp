// GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 8: rank the devices
// Build: make 08_rank_devices
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <utility>
#include <vector>

// The tables and the score of slides 5 to 7.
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

// One workload: score the six devices, print the winner first.
void rank(const Workload& w) {
    std::vector<std::pair<int, const char*>> rows;
    for (std::size_t d = 0; d < kDevices.size(); ++d) {
        rows.emplace_back(score(kDevices[d], w, d), kDevices[d].name);
    }
    std::stable_sort(rows.begin(), rows.end(),  // ties keep table order
      [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [points, name] : rows) {
        std::printf("  %-9s %3d\n", name, points);
    }
}

int main() {
    // The decision matrix of the episode: four workloads, six devices, 24 scores.
    for (const Workload& w : kWorkloads) {
        std::printf("%s\n", w.name);
        rank(w);
    }
    std::printf("\na gap of a few points is a tie: the matrix narrows the field, a benchmark decides.\n");
    return 0;
}
