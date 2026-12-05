// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 7: score, gate and rank
// Build: make 07_score_and_rank
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

// The tables of slides 5 and 6.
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

// Market data feed handler: what this workload cares about.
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

// Score 0 to 100: weighted traits, gated by the fit (episode 2).
// Eight multiplies per device: the cost is thinking, not compute.
int score(const Device& d, const Workload& w, std::size_t device) {
    int base = 0;                          // at most 100 * 5 = 500
    for (std::size_t t = 0; t < kTraits; ++t) {
        base += w.weight[t] * d.trait[t];
    }
    return base * w.fit[device] / 25;      // fit 0 erases the device
}
// rank(w): score all six, stable_sort descending, then
//   rows[0] is the winner and rows[1] the runner up: keep both.
using Rows = std::vector<std::pair<int, const char*>>;
Rows rank(const Workload& w) {
    Rows rows;
    for (std::size_t d = 0; d < kDevices.size(); ++d) {
        rows.emplace_back(score(kDevices[d], w, d), kDevices[d].name);
    }
    std::stable_sort(rows.begin(), rows.end(),  // ties keep table order
      [](const auto& a, const auto& b) { return a.first > b.first; });
    std::printf("%s\n", w.name);
    for (const auto& [points, name] : rows) {
        std::printf("  %-9s %3d\n", name, points);
    }
    return rows;
}

int main() {
    const Rows rows = rank(kFeedHandler);
    std::printf("\nwinner    %-9s %3d  build it, then measure it end to end\n", rows[0].second, rows[0].first);
    std::printf("runner up %-9s %3d  the baseline of the benchmark and the fallback path\n", rows[1].second,
                rows[1].first);
    std::printf("gap       %d points between first and second, %d between second and third\n",
                rows[0].first - rows[1].first, rows[1].first - rows[2].first);
    std::printf("a gap of a few points is a tie: the scorecard narrows the field, a benchmark decides.\n");

    // The numbers of the slide and of the figure: integer math gives the same table on every toolchain.
    const bool as_slide = std::strcmp(rows[0].second, "FPGA") == 0 && rows[0].first == 72 &&
                          std::strcmp(rows[1].second, "CPU") == 0 && rows[1].first == 59 &&
                          std::strcmp(rows[2].second, "SmartNIC") == 0 && rows[2].first == 56;
    if (!as_slide) {
        std::printf("ERROR: the ranking differs from the slide (FPGA 72, CPU 59, SmartNIC 56)\n");
        return 1;
    }
    return 0;
}
