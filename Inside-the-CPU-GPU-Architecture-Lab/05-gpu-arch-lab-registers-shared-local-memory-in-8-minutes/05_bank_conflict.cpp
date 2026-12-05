// GPU Registers and Shared Memory in 8 Minutes - slide 5: bank conflict: lanes that wait in line
// Build: make 05_bank_conflict
//
// On chip memory is built from banks, and one bank serves one access per step. The model puts
// neighbouring addresses in different banks (bank = addr % BANKS). A warp issues one load to its 8
// lanes: with stride 1 the lanes land on 8 banks, with stride 8 they all land on bank 0 and wait.
// BANKS = 8 is a parameter of the model, not a fact about any GPU.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iostream>

// ---- the simulator, identical in every episode (only the parts this file uses) ----
constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

struct Counters {                                // what the hardware would pay; kernels and helpers bump them
    std::uint64_t steps = 0;                     // instructions issued to the warp (one per lockstep step)
    std::uint64_t idle_lane_steps = 0;           // lane was masked off while the warp ran a step
    std::uint64_t mem_transactions = 0;          // trips to global memory
    std::uint64_t stalls = 0;                    // steps a warp waited on memory
};

template <class Kernel>                          // Kernel: void(int tid, Counters&)
void run_warp(Kernel kernel, int first_tid, int n_threads, Counters& c) {
    for (int lane = 0; lane < WARP; ++lane) {    // lockstep: same kernel, tid differs per lane
        int tid = first_tid + lane;
        if (tid < n_threads) kernel(tid, c);     // padded lanes past n_threads do nothing
        else ++c.idle_lane_steps;
    }
    ++c.steps;
}
// ---- end of the simulator ----

// ---- the slide (the part that cannot live inside main) ----
constexpr int BANKS = 8;               // one bank: one access per step

int main() {
    std::cout << "one warp of " << WARP << " lanes, one load each, " << BANKS << " banks\n\n";
    std::cout << "stride  transactions  deepest queue  stalls\n";
    for (int stride : {1, 2, 4, 8}) {
        Counters c;
        // ---- the slide ----
        // the simulator from episode 2: run_warp, Counters
        std::array<int, BANKS> queue{};        // lanes waiting on each bank
        auto kernel = [&](int tid, Counters& cnt) {
            int addr = tid * stride;           // stride 1: eight banks
            ++queue[addr % BANKS];             // stride 8: all lanes on bank 0
            ++cnt.mem_transactions;
        };
        run_warp(kernel, 0, WARP, c);          // 8 lanes issue the same load
        int deepest = *std::max_element(queue.begin(), queue.end());
        c.stalls += deepest - 1;               // the warp waits for one lane
        // ---- end of the slide ----

        std::cout << "  " << stride << "\t    " << c.mem_transactions << "\t\t  " << deepest << "\t\t " << c.stalls
                  << "\n";
    }
    std::cout << "\nsame kernel, same 8 transactions: only the layout decides whether the warp stalls.\n";
    return 0;
}
