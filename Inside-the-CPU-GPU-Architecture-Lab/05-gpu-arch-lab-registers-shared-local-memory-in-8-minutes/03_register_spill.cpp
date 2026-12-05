// GPU Registers and Shared Memory in 8 Minutes - slide 3: registers and register spilling
// Build: make 03_register_spill
//
// A model of the register file: REGS registers per thread. A kernel with more live values than
// registers spills the rest to slow memory, and every use of a spilled value is a store plus a load.
// The simulator from episode 2 runs 64 threads and the counter shows the traffic nobody wrote.
// REGS = 16 is a parameter of the model, not a fact about any GPU.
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

template <class Kernel>                          // a block of threads is cut into warps
void run_block(Kernel kernel, int n_threads, Counters& c) {
    for (int first = 0; first < n_threads; first += WARP) run_warp(kernel, first, n_threads, c);
}
// ---- end of the simulator ----

// ---- the slide (the part that cannot live inside main) ----
constexpr unsigned REGS = 16;          // registers per thread, a model
unsigned spilled(unsigned live) {      // live values that do not fit
    return live > REGS ? live - REGS : 0u;
}

int main() {
    unsigned uses = 10;                // how many times the kernel touches each spilled value

    std::cout << "register file: " << REGS << " registers per thread, 64 threads, " << uses
              << " uses per spilled value\n\n";
    std::cout << "live values  spilled  transactions per thread  transactions, 64 threads\n";
    for (unsigned live : {8u, 16u, 20u, 32u}) {
        Counters c;
        // ---- the slide ----
        // the simulator from episode 2: run_block, Counters
        auto kernel = [&](int, Counters& cnt) {  // a spilled value, per use:
            cnt.mem_transactions += 2u * spilled(live) * uses;  // store + load
        };
        run_block(kernel, 64, c);              // all 64 threads pay the same
        // ---- end of the slide ----

        std::cout << "  " << live << "\t\t" << spilled(live) << "\t\t" << 2u * spilled(live) * uses
                  << "\t\t\t" << c.mem_transactions << "\n";
    }
    std::cout << "\nup to " << REGS << " live values the kernel never leaves its registers;\n"
              << "past that, every thread pays the spill, and none of it is visible in the source.\n";
    return 0;
}
