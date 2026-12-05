// FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 7: clock the pipeline cycle by cycle
// Build: make 07_clock
#include <iomanip>
#include <iostream>

static const char* kStage[4] = {"parse", "filter", "book", "decide"};
struct Reg { bool valid = false; int item = 0; };

// One clock edge: every register takes its neighbour's value.
void tick(Reg stage[4], Reg input) {
    for (int i = 3; i > 0; --i) stage[i] = stage[i - 1]; // back first
    stage[0] = input;                        // a new item enters
}

static void print_header() {
    std::cout << "cycle";
    for (int i = 0; i < 4; ++i) std::cout << std::setw(8) << kStage[i];
    std::cout << "   out\n";
}

static void print_cycle(int cycle, const Reg stage[4]) {
    std::cout << std::setw(5) << cycle;
    for (int i = 0; i < 4; ++i) {
        if (stage[i].valid) std::cout << std::setw(7) << '#' << stage[i].item;
        else std::cout << std::setw(8) << "..";                    // empty: still filling, or a bubble
    }
    if (stage[3].valid) std::cout << "   item " << stage[3].item << " done";
    std::cout << '\n';
}

int main() {
    Reg stage[4];
    int done = 0;

    std::cout << "run 1: one item per clock\n";
    print_header();
    for (int cycle = 1; cycle <= 8; ++cycle) {
        tick(stage, Reg{true, cycle});           // one item per clock
        print_cycle(cycle, stage);               // who is in which stage
        if (stage[3].valid) ++done;              // leaves at this edge
    }
    // Cycles 1 to 3: filling. Cycle 4 on: one result per clock.
    std::cout << "8 cycles, " << done << " results: 3 cycles of fill, then one result per clock\n\n";
    bool ok = done == 5;

    // Run 2: no packet arrives in cycle 3, so a bubble enters and travels through like any item.
    // Every item records the cycle it entered; the latency must be 4 clocks for all of them.
    std::cout << "run 2: no input in cycle 3, a bubble travels through\n";
    print_header();
    Reg pipe[4];
    int entered[16] = {};
    int next_item = 1, worst = 0, best = 99, results = 0;
    for (int cycle = 1; cycle <= 10; ++cycle) {
        bool packet = cycle != 3 && cycle <= 7;                     // the wire is silent in cycle 3 and after 7
        Reg input{};
        if (packet) {
            input = Reg{true, next_item};
            entered[next_item++] = cycle;
        }
        tick(pipe, input);
        print_cycle(cycle, pipe);
        if (pipe[3].valid) {
            int latency = cycle - entered[pipe[3].item] + 1;        // clocks from entering to finishing
            worst = latency > worst ? latency : worst;
            best = latency < best ? latency : best;
            ++results;
        }
    }
    std::cout << results << " results, latency best " << best << " and worst " << worst << " clocks: the bubble delayed nobody\n";
    std::cout << "at a typical 4 ns clock: " << worst * 4 << " ns for every item, 250 million items per second when the input is busy\n";
    ok = ok && results == 6 && best == 4 && worst == 4;
    return ok ? 0 : 1;
}
