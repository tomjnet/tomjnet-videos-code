// SIMD, SIMT and Parallel Execution in 7 Minutes - slide 5: the simulator: counters and blocks
// Build: make 05_simulator_counters
//
// The slide shows WARP, Counters and run_block. Below is the whole simulator of the lab, in the order every
// later episode pastes it (run_warp has to be declared before run_block calls it).
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>

constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

struct Counters {                                // what the hardware would pay; kernels and helpers bump them
    std::uint64_t steps = 0;                     // instructions issued to the warp (one per lockstep step)
    std::uint64_t idle_lane_steps = 0;           // lane was masked off while the warp ran a step
    std::uint64_t mem_transactions = 0;          // trips to global memory
    std::uint64_t stalls = 0;                    // steps a warp waited on memory
};

struct Lane { int tid = 0; bool active = true; };    // one SIMT thread of the warp
using Mask = std::array<bool, WARP>;                 // which lanes take the current step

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

int main() {
    std::cout << "WARP = " << WARP << " lanes per warp: a parameter of the model, not a vendor fact\n\n";

    // run_block cuts a block of threads into warps: watch the two counters this episode uses
    const int blocks[] = {1, 8, 16, 20, 100, 1024};
    std::cout << "n_threads  warps (steps)  idle_lane_steps  kernel calls\n";
    for (int n_threads : blocks) {
        Counters c;
        std::uint64_t calls = 0;
        auto kernel = [&](int, Counters&) { ++calls; };          // does no work: we only count
        run_block(kernel, n_threads, c);
        std::cout << "  " << n_threads << "\t\t" << c.steps << "\t\t" << c.idle_lane_steps << "\t\t" << calls << "\n";
        if (calls != static_cast<std::uint64_t>(n_threads)) {
            std::cout << "error: every thread must run the kernel exactly once\n";
            return 1;
        }
        if (c.steps * WARP != calls + c.idle_lane_steps) {
            std::cout << "error: issued lane steps must equal useful plus idle lane steps\n";
            return 1;
        }
    }

    Counters fresh;
    std::cout << "\nthe other two counters wake up in the memory episodes: mem_transactions = "
              << fresh.mem_transactions << ", stalls = " << fresh.stalls << "\n";
    std::cout << "steps x WARP = kernel calls + idle_lane_steps held for every block size above\n";
    return 0;
}
