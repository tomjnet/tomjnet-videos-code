// SIMD, SIMT and Parallel Execution in 7 Minutes - slide 7: eight lanes, one kernel
// Build: make 07_eight_lanes
//
// Eight lanes run the same kernel on different data. The instruction trace is printed once, because the warp
// is issued each instruction one time, and the data of the eight lanes is printed side by side.
#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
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

// helper of this episode, next to the simulator: one instruction, taken by the active lanes only
template <class Fn>
void step(const Mask& mask, Counters& c, Fn fn) {
    for (int lane = 0; lane < WARP; ++lane) {
        if (mask[static_cast<std::size_t>(lane)]) fn(lane);
        else ++c.idle_lane_steps;
    }
    ++c.steps;
}

static void print_lanes(const char* instruction, const std::array<int, WARP>& values) {
    std::cout << "  " << std::left << std::setw(16) << instruction << std::right;
    for (int v : values) std::cout << std::setw(5) << v;
    std::cout << "\n";
}

int main() {
    std::array<int, WARP> a{1, 2, 3, 4, 5, 6, 7, 8};
    std::array<int, WARP> b{8, 7, 6, 5, 4, 3, 2, 1}, out{};
    // one kernel, written as scalar code: tid picks the data
    auto kernel = [&](int tid, Counters&) {
        out[tid] = 2 * a[tid] + b[tid];      // same instruction, own lane
    };
    Counters c;
    run_warp(kernel, 0, WARP, c);            // 8 lanes, 1 issued step
    // trace, printed once: load a, load b, mul, add, store
    // out = 10 11 12 13 14 15 16 17, c.steps = 1, idle lanes = 0

    std::cout << "run_warp(kernel, 0, WARP, c)\n";
    print_lanes("out[tid]", out);
    std::cout << "  c.steps = " << c.steps << ", c.idle_lane_steps = " << c.idle_lane_steps << "\n\n";

    // The same kernel one instruction at a time. Every lane has its own registers r0 and r1; the name of the
    // instruction is printed once, the register of the eight lanes side by side.
    std::array<int, WARP> r0{}, r1{}, traced{};
    Mask all{};
    all.fill(true);
    Counters trace;
    std::cout << "instruction trace (issued once)   lane 0 to lane " << WARP - 1 << "\n";
    step(all, trace, [&](int lane) { auto i = static_cast<std::size_t>(lane); r0[i] = a[i]; });
    print_lanes("load a[tid]", r0);
    step(all, trace, [&](int lane) { auto i = static_cast<std::size_t>(lane); r1[i] = b[i]; });
    print_lanes("load b[tid]", r1);
    step(all, trace, [&](int lane) { auto i = static_cast<std::size_t>(lane); r0[i] = 2 * r0[i]; });
    print_lanes("mul by 2", r0);
    step(all, trace, [&](int lane) { auto i = static_cast<std::size_t>(lane); r0[i] = r0[i] + r1[i]; });
    print_lanes("add", r0);
    step(all, trace, [&](int lane) { auto i = static_cast<std::size_t>(lane); traced[i] = r0[i]; });
    print_lanes("store out[tid]", traced);

    std::cout << "\n" << trace.steps << " instructions issued, " << trace.steps * WARP << " lane steps executed, "
              << trace.idle_lane_steps << " idle: nobody wrote vector code\n";
    if (traced != out) {
        std::cout << "error: the traced lanes differ from the kernel result\n";
        return 1;
    }
    return 0;
}
