// GPU Cores, SMs and Compute Units in 8 Minutes - slide 9: threads land on the compute block
// Build: make 09_warp_on_block
//
// The simulator from episode 2 (unchanged) runs 100 threads; the counters say how many warps were
// issued and how many padded lanes did nothing. The model of the compute block then says how many of
// those warps its execution units can run at the same time. Counts are model parameters.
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

int main() {
    constexpr int N = 100;
    int in[N];
    int out[N] = {};
    for (int i = 0; i < N; ++i) in[i] = i + 1;
    int units = 64;                              // execution units of one compute block (slide 7)

    // ---- the slide ----
    // the simulator from episode 2: run_warp, run_block, Counters
    Counters c;
    auto kernel = [&](int tid, Counters&) { out[tid] = 2 * in[tid]; };
    run_block(kernel, 100, c);             // 100 threads, warps of WARP = 8

    int warps = static_cast<int>(c.steps);          // 13 warps issued
    int lanes = warps * WARP;                       // 104 lanes, 100 used
    int at_once = units / WARP;                     // 64 units: 8 warps
    int rounds = (warps + at_once - 1) / at_once;   // 2 rounds on one block
    // c.idle_lane_steps == 4: padded lanes hold a unit, compute nothing
    // ---- end of the slide ----

    bool correct = true;
    for (int i = 0; i < N; ++i)
        if (out[i] != 2 * in[i]) correct = false;

    std::cout << "threads asked for        : " << N << "\n";
    std::cout << "warps issued (c.steps)   : " << warps << "\n";
    std::cout << "lanes, one unit each     : " << lanes << "\n";
    std::cout << "idle lane steps (padding): " << c.idle_lane_steps << "\n";
    std::cout << "execution units in block : " << units << "\n";
    std::cout << "warps running at once    : " << at_once << "\n";
    std::cout << "rounds on one block      : " << rounds << "\n";
    std::cout << "memory transactions, stalls (not modelled yet): " << c.mem_transactions << ", " << c.stalls << "\n";
    std::cout << "kernel result            : " << (correct ? "every out[tid] == 2 * in[tid]" : "WRONG") << "\n";

    for (int threads : {96, 100, 128}) {             // a multiple of the warp width wastes no units
        Counters k;
        run_block([](int, Counters&) {}, threads, k);
        std::cout << "  " << threads << " threads: " << k.steps << " warps, " << k.idle_lane_steps << " padded lanes\n";
    }

    bool ok = correct && warps == 13 && lanes == 104 && c.idle_lane_steps == 4u && rounds == 2;
    return ok ? 0 : 1;
}
