// SIMD, SIMT and Parallel Execution in 7 Minutes - slide 6: the simulator: one warp in lockstep
// Build: make 06_simulator_run_warp
//
// The slide shows Lane, Mask and run_warp. This program runs the last, padded warp of a block of 20 threads
// and prints its lanes and its active mask next to what run_warp counted.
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

int main() {
    const int n_threads = 20;                    // the work: threads 0 to 19
    const int first_tid = 16;                    // third warp of the block: lanes hold tid 16 to 23

    // the same picture run_warp has in its head: one Lane per slot, and the active mask of the step
    std::array<Lane, WARP> lanes{};
    Mask mask{};
    for (std::size_t lane = 0; lane < lanes.size(); ++lane) {
        lanes[lane].tid = first_tid + static_cast<int>(lane);
        lanes[lane].active = lanes[lane].tid < n_threads;
        mask[lane] = lanes[lane].active;
    }

    Counters c;
    std::array<bool, WARP> ran{};
    auto kernel = [&](int tid, Counters&) { ran[static_cast<std::size_t>(tid - first_tid)] = true; };
    run_warp(kernel, first_tid, n_threads, c);

    std::cout << "warp with first_tid = " << first_tid << ", n_threads = " << n_threads << "\n";
    std::cout << "lane         ";
    for (std::size_t lane = 0; lane < lanes.size(); ++lane) std::cout << lane << "\t";
    std::cout << "\ntid          ";
    for (const Lane& l : lanes) std::cout << l.tid << "\t";
    std::cout << "\nactive mask  ";
    for (bool bit : mask) std::cout << (bit ? 1 : 0) << "\t";
    std::cout << "\nkernel ran   ";
    for (bool r : ran) std::cout << (r ? "run" : "idle") << "\t";
    std::cout << "\n\n";

    std::uint64_t masked_off = 0;
    for (std::size_t lane = 0; lane < mask.size(); ++lane) {
        if (!mask[lane]) ++masked_off;
        if (mask[lane] != ran[lane]) {
            std::cout << "error: lane " << lane << " disagrees with the active mask\n";
            return 1;
        }
    }
    std::cout << "c.steps = " << c.steps << " (the warp was issued one step)\n";
    std::cout << "c.idle_lane_steps = " << c.idle_lane_steps << ", lanes masked off = " << masked_off << "\n";
    std::cout << "the loop is sequential because this is a model: read it as all " << WARP << " lanes at once\n";
    return c.idle_lane_steps == masked_off ? 0 : 1;
}
