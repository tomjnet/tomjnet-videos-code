// GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 9: past the plateau: spills
// Build: make 09_spill_cost
//
// Forcing the particle step of slide 7 from 50 to 100 percent occupancy: the register file is shared
// by twice as many threads, six values per thread no longer fit and spill to memory. The simulator
// from episode 2 (unchanged) counts one store and one load per spilled value, per thread, per step of
// the kernel. Real compilers and drivers decide spills differently; the direction is the same.
#include <algorithm>
#include <cstdint>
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

// ---- the slide ----
// the simulator from episode 2: run_block and Counters
Counters one_step(int regs_needed, int regs_given, int threads) {
    int spilled = std::max(0, regs_needed - regs_given);
    Counters c;
    auto kernel = [&](int, Counters& k) {    // same kernel, every tid
        k.mem_transactions += 2 * spilled;   // one store, one load
    };
    run_block(kernel, threads, c);
    return c;
}
// 384 threads, 16 registers each: 0 spills, 0 extra transactions
// 768 threads, 10 registers each: 6 spills, 9216 transactions
// ---- end of the slide ----

static std::uint64_t report(const char* label, int regs_needed, int registers, int threads, int max_threads) {
    int regs_given = std::min(regs_needed, registers / threads);
    Counters c = one_step(regs_needed, regs_given, threads);
    std::cout << label << "\n";
    std::cout << "  resident threads           : " << threads << " of " << max_threads << " (occupancy "
              << 100 * threads / max_threads << "%)\n";
    std::cout << "  registers per thread       : " << regs_given << " of " << regs_needed << " needed, "
              << regs_needed - regs_given << " values spill\n";
    std::cout << "  warps issued (c.steps)     : " << c.steps << ", idle lane steps: " << c.idle_lane_steps << "\n";
    std::cout << "  extra memory transactions  : " << c.mem_transactions << " per step of the kernel\n";
    return c.mem_transactions;
}

int main() {
    const int registers = 7680, max_threads = 768, regs_needed = 16;   // SmLimits and the particle step

    std::uint64_t at_50 = report("particle step at the occupancy its registers allow", regs_needed, registers, 384, max_threads);
    std::uint64_t at_100 = report("particle step forced to every warp slot", regs_needed, registers, 768, max_threads);

    std::cout << "\nslide 8 said 50% already keeps the execution units busy, so the extra 384 threads add no\n";
    std::cout << "throughput, and each of the " << at_100 << " transactions is one more stall on a memory path that the\n";
    std::cout << "whole SM shares. Occupancy is a diagnosis, not a score.\n";

    bool ok = at_50 == 0u && at_100 == 9216u;
    return ok ? 0 : 1;
}
