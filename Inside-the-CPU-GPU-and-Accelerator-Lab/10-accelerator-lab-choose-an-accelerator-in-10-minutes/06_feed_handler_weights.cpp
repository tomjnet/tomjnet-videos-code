// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 6: weights for a market data feed handler
// Build: make 06_feed_handler_weights
#include <array>
#include <cstddef>
#include <cstdio>

// The traits and the devices of slide 5.
enum Trait { Prog, Determ, Thru, Prec, Power, Eco, Cost, Risk,
             kTraits };
constexpr std::array<const char*, kTraits> kTraitNames{
    "programmability", "determinism", "throughput", "precision flexibility",
    "power efficiency", "ecosystem", "cost", "delivery risk"};
constexpr std::array<const char*, 6> kDeviceNames{"CPU", "GPU", "FPGA", "SmartNIC", "DPU", "TPU"};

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

constexpr std::array<const char*, 6> kFitWhy{
    "kernel bypass on pinned cores does this today",
    "lookaside over PCIe, wants batches: the wrong shape",
    "inline feed handlers are what trading firms build on it",
    "inline filtering and steering, less room for logic",
    "ARM cores on the card: works, without fixed latency",
    "no tensor work in a feed: cannot run it"};

int main() {
    std::printf("%s: weights\n", kFeedHandler.name);
    int total = 0;
    for (std::size_t t = 0; t < kTraits; ++t) {
        std::printf("  %-22s %3d  ", kTraitNames[t], kFeedHandler.weight[t]);
        for (int i = 0; i < kFeedHandler.weight[t]; i += 5) std::printf("#");
        std::printf("\n");
        total += kFeedHandler.weight[t];
    }
    std::printf("  %-22s %3d\n", "total", total);

    std::printf("\nfit gate per device, 0 cannot run it, 5 built for it\n");
    for (std::size_t d = 0; d < kDeviceNames.size(); ++d) {
        std::printf("  %-9s %d  %s\n", kDeviceNames[d], kFeedHandler.fit[d], kFitWhy[d]);
    }
    std::printf("\nthe weights are an opinion about the product, written down so it can be argued with.\n");

    if (total != 100) {                       // a row that does not add up to 100 breaks the 0 to 100 scale
        std::printf("ERROR: the weights add up to %d, not 100\n", total);
        return 1;
    }
    return 0;
}
