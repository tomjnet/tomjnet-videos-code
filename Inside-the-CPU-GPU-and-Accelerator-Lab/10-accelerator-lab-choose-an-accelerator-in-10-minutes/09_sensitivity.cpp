// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 9: sensitivity: the weights are yours
// Build: make 09_sensitivity
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

// The tables, the score and the rank of slides 5 to 7.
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

struct Workload {
    const char* name;
    std::array<int, kTraits> weight;  // adds up to 100
    std::array<int, 6> fit;           // per device: 0 cannot run it
};
constexpr Workload kFeedHandler{
    "market data feed handler",
    // Prog Determ Thru Prec Power Eco Cost Risk
    {5,     35,    15,  5,   5,    5,  10,  20},
    // CPU GPU FPGA SmartNIC DPU TPU
    {4,    1,  5,   4,       3,  0}};

int score(const Device& d, const Workload& w, std::size_t device) {
    int base = 0;                          // at most 100 * 5 = 500
    for (std::size_t t = 0; t < kTraits; ++t) {
        base += w.weight[t] * d.trait[t];
    }
    return base * w.fit[device] / 25;      // fit 0 erases the device
}

using Rows = std::vector<std::pair<int, const char*>>;
Rows rank(const Workload& w) {
    Rows rows;
    for (std::size_t d = 0; d < kDevices.size(); ++d) {
        rows.emplace_back(score(kDevices[d], w, d), kDevices[d].name);
    }
    std::stable_sort(rows.begin(), rows.end(),  // ties keep table order
      [](const auto& a, const auto& b) { return a.first > b.first; });
    if (w.name[0] != '\0') {
        std::printf("%s\n", w.name);
        for (const auto& [points, name] : rows) {
            std::printf("  %-9s %3d\n", name, points);
        }
    }
    return rows;
}

int main() {
    rank(kFeedHandler);
    std::printf("\n");

    // The weights are yours. Same workload, a different company:
    // four engineers, no FPGA experience, three months to ship.
    Workload small_team = kFeedHandler;
    small_team.name   = "feed handler, small team";
    //                  Prog Determ Thru Prec Power Eco Cost Risk
    small_team.weight = {10,  20,    10,  0,   5,    5,  15,  35};
    const Rows flipped = rank(small_team);   // CPU 66, FPGA 58, SmartNIC 53

    // Determinism led before: FPGA 72, CPU 59. The winner flipped.
    // A gap of a few points is a tie: prototype both, then decide.

    // Where does it flip? Move weight from determinism to delivery risk, five points at a time.
    std::printf("\nmoving weight from determinism to risk, 5 points per step\n");
    std::printf("  %7s %5s   %-9s %6s   %-9s %6s\n", "determ", "risk", "winner", "score", "second", "score");
    Workload sweep = kFeedHandler;
    sweep.name = "";                          // an empty name keeps rank() quiet
    while (sweep.weight[Determ] >= 5) {
        const Rows rows = rank(sweep);
        const int gap = rows[0].first - rows[1].first;
        std::printf("  %7d %5d   %-9s %6d   %-9s %6d%s\n", sweep.weight[Determ], sweep.weight[Risk], rows[0].second,
                    rows[0].first, rows[1].second, rows[1].first, gap <= 3 ? "   a tie: prototype both" : "");
        sweep.weight[Determ] -= 5;
        sweep.weight[Risk] += 5;
    }
    std::printf("nothing about the hardware changed between the rows: only what the company cares about.\n");

    if (std::strcmp(flipped[0].second, "CPU") != 0 || flipped[0].first != 66 || flipped[1].first != 58) {
        std::printf("ERROR: the small team ranking differs from the slide (CPU 66, FPGA 58)\n");
        return 1;
    }
    return 0;
}
