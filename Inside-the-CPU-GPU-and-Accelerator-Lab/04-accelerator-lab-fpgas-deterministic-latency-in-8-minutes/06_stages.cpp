// FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 6: a feed handler as four stages
// Build: make 06_stages
#include <iostream>

// Four stages of a feed handler, one clock each.
const char* kStage[4] = {"parse", "filter", "book", "decide"};

// The register in front of each stage: a valid bit plus the item.
struct Reg { bool valid = false; int item = 0; };

static const char* kWork[4] = {
    "decode the exchange packet into symbol, side, price, size",
    "keep it only if the symbol is on our watch list",
    "update the best bid and ask of that symbol",
    "compare with the strategy limit: send an order or not",
};

int main() {
    Reg stage[4];          // what each stage holds in this cycle

    // An item enters only at stage 0 and nothing ever skips a stage,
    // so every item leaves exactly 4 clocks after it entered.
    // valid == false is a bubble: an empty slot that still moves along.

    std::cout << "a model of the hardware, clocked by a loop: one iteration is one clock edge\n\n";

    // One packet (item 7) arrives in cycle 1, then the wire is silent: bubbles follow it.
    int entered = 0, left = 0;
    for (int cycle = 1; cycle <= 6; ++cycle) {
        for (int i = 3; i > 0; --i) stage[i] = stage[i - 1];      // every register takes its neighbour
        stage[0] = (cycle == 1) ? Reg{true, 7} : Reg{};           // a packet, or a bubble
        if (cycle == 1) entered = cycle;

        std::cout << "cycle " << cycle << ": ";
        for (int i = 0; i < 4; ++i) {
            std::cout << kStage[i] << '=';
            if (stage[i].valid) std::cout << '#' << stage[i].item;
            else std::cout << "..";                                // a bubble
            std::cout << (i < 3 ? "  " : "\n");
        }
        for (int i = 0; i < 4; ++i)
            if (stage[i].valid) std::cout << "         item " << stage[i].item << " in " << kStage[i] << ": " << kWork[i] << '\n';
        if (stage[3].valid) left = cycle;                           // finishes at the end of this cycle
    }

    int latency = left - entered + 1;
    std::cout << "\nitem 7 entered in cycle " << entered << " and finished in cycle " << left << ": " << latency << " clocks\n";
    std::cout << "no queue, no lock, no scheduler: the only way forward is one stage per clock\n";
    std::cout << "at a typical 250 MHz clock (4 ns) that is " << latency * 4 << " ns, for this item and for every other one\n";
    return latency == 4 ? 0 : 1;
}
