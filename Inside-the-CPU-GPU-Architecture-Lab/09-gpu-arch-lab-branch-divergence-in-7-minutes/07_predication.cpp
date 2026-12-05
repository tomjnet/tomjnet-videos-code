// Branch Divergence in 7 Minutes: When GPU Threads Disagree - slide 7: predication: arithmetic instead of a branch
// Build: make 07_predication
//
// A short if (clamp negative values to zero) as a masked branch, then branch free: the compare becomes a
// number and every lane runs every step. The last lines show why predicating long sides gains nothing.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

struct Counters {                                // what the hardware would pay; kernels and helpers bump them
    std::uint64_t steps = 0;                     // instructions issued to the warp (one per lockstep step)
    std::uint64_t idle_lane_steps = 0;           // lane was masked off while the warp ran a step
    std::uint64_t mem_transactions = 0;          // trips to global memory
    std::uint64_t stalls = 0;                    // steps a warp waited on memory
};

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

// helper next to the simulator from episode 2: one masked step
template <class Fn>                     // Fn: void(int lane)
void step(const Mask& m, Counters& c, Fn fn) {
    for (int lane = 0; lane < WARP; ++lane) {
        if (m[lane]) fn(lane);          // active lane runs the step
        else ++c.idle_lane_steps;       // masked lane waits, still paid
    }
    ++c.steps;                          // one instruction issued
}
bool any(const Mask& m) {               // does any lane need this side
    return std::find(m.begin(), m.end(), true) != m.end();
}

constexpr int N = 512;                           // threads in the block: 64 warps
static std::vector<int> x(N), y(N), keep(N);

// if (x[tid] < 0) y[tid] = 0; else y[tid] = x[tid];   as the warp runs it: both sides are one step long
void clamp_warp(int first, int n, Counters& c) {
    Mask then_m{}, else_m{};
    run_warp([&](int tid, Counters&) {           // 1 step: the compare
        then_m[tid - first] = x[tid] < 0;
        else_m[tid - first] = x[tid] >= 0; }, first, n, c);
    if (any(then_m)) step(then_m, c, [&](int l) { y[first + l] = 0; });
    if (any(else_m)) step(else_m, c, [&](int l) { y[first + l] = x[first + l]; });
}

int main() {
    std::mt19937 rng(42);                        // the same 512 values as 06_random_vs_sorted
    for (int& v : x) v = static_cast<int>(rng() % 199u) - 99;

    // if (x[tid] < 0) y[tid] = 0; else y[tid] = x[tid];    short sides
    Counters br, pr;
    for (int f = 0; f < N; f += WARP) clamp_warp(f, N, br);   // masks
    std::vector<int> y_branch = y;
    std::fill(y.begin(), y.end(), -1);
    // predication: the compare becomes a number, every lane runs it
    auto cmp = [&](int tid, Counters&) { keep[tid] = x[tid] >= 0; };
    auto mul = [&](int tid, Counters&) { y[tid] = x[tid] * keep[tid]; };
    run_block(cmp, N, pr);                  // 1 step per warp, no mask
    run_block(mul, N, pr);                  // 1 step per warp, no mask
    // branch:     192 steps, 512 idle lane steps on random data
    // predicated: 128 steps,   0 idle lane steps on any data

    std::cout << "clamp to zero, " << N << " threads, random order\n";
    std::cout << "  branch:     steps = " << br.steps << ", idle_lane_steps = " << br.idle_lane_steps << "\n";
    std::cout << "  predicated: steps = " << pr.steps << ", idle_lane_steps = " << pr.idle_lane_steps << "\n";
    bool same = y == y_branch;
    std::cout << "  same y from both versions: " << (same ? "yes" : "NO") << "\n";

    Counters pr_sorted;                          // predication does not care about the order of the data
    std::sort(x.begin(), x.end());
    run_block(cmp, N, pr_sorted);
    run_block(mul, N, pr_sorted);
    std::cout << "  predicated, sorted data: steps = " << pr_sorted.steps << ", idle_lane_steps = "
              << pr_sorted.idle_lane_steps << " (unchanged)\n\n";

    // The honest warning of the slide: sides of 4 and 2 steps, predicated. Every lane computes both sides
    // and a last step selects one result, so the warp pays 1 + 4 + 2 + 1 steps on any data.
    Counters long_pr;
    auto one_step = [](int, Counters&) {};       // one instruction of a side, run by every lane
    for (int s = 0; s < 1 + 4 + 2 + 1; ++s) run_block(one_step, N, long_pr);
    std::cout << "long sides (4 and 2 steps), predicated: steps = " << long_pr.steps << ", idle_lane_steps = "
              << long_pr.idle_lane_steps << "\n";
    std::cout << "the divergent branch of 06_random_vs_sorted paid 448 steps: no gain, the waste only moved\n";
    std::cout << "from idle lanes to results that are computed and thrown away\n";

    bool ok = same && br.steps == 192 && br.idle_lane_steps == 512 && pr.steps == 128 && pr.idle_lane_steps == 0 &&
              pr_sorted.steps == 128 && long_pr.steps == 512;
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
