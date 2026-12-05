// SIMD, SIMT and Parallel Execution in 7 Minutes - slide 8: lane utilization, and what comes next
// Build: make 08_lane_utilization
//
// 20 threads in warps of 8: the last warp is padded. Lane utilization is useful lane steps over issued ones.
#include <initializer_list>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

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

static double utilization(int n_threads) {       // the slide's arithmetic for any block size
    Counters c;
    run_block([](int, Counters&) {}, n_threads, c);
    double lanes = double(c.steps) * WARP;
    return (lanes - double(c.idle_lane_steps)) / lanes;
}

int main() {
    std::vector<int> in(20), out(20);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = static_cast<int>(i) + 1;

    Counters c;
    auto kernel = [&](int tid, Counters&) { out[tid] = in[tid] * in[tid]; };
    run_block(kernel, 20, c);                // 20 threads: 3 warps of 8
    // c.steps = 3, c.idle_lane_steps = 4: the last warp is padded
    double lanes = double(c.steps) * WARP;   // 24 lane steps issued
    double used = lanes - double(c.idle_lane_steps);
    // lane utilization = used / lanes = 20 / 24, about 83 percent

    std::cout << "run_block(kernel, 20, c)\n";
    std::cout << "  c.steps = " << c.steps << ", c.idle_lane_steps = " << c.idle_lane_steps << "\n";
    std::cout << "  lane steps issued = " << lanes << ", useful = " << used << "\n";
    std::cout << std::fixed << std::setprecision(1);
    std::cout << "  lane utilization = " << 100.0 * used / lanes << " percent\n";
    std::cout << "  out[19] = " << out[19] << " (every thread squared its own element)\n\n";

    std::cout << "n_threads  lane utilization\n";
    for (int n : {1, 5, 8, 20, 100, 1000, 1024}) {
        std::cout << std::setw(8) << n << std::setw(14) << 100.0 * utilization(n) << " percent\n";
    }
    std::cout << "padding costs the most on small blocks; a multiple of WARP wastes no lane\n";

    bool ok = c.steps == 3 && c.idle_lane_steps == 4 && out[19] == 400;
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
