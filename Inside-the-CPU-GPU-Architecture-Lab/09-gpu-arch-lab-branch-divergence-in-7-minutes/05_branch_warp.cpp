// Branch Divergence in 7 Minutes: When GPU Threads Disagree - slide 5: the branch as the warp runs it
// Build: make 05_branch_warp
//
// One warp, one data dependent if: the compare step, then the heavy side under then_m, then the light side
// under else_m. A warp that diverges pays 1 + 4 + 2 steps; a warp that agrees pays 1 + 4 or 1 + 2.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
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

constexpr int THEN_STEPS = 4;                    // the heavy side is four instructions long in the model
constexpr int ELSE_STEPS = 2;                    // the light side is two
static int heavy_op(int v) { return (v * v + 3) * v - 1; }   // mul, add, mul, sub
static int light_op(int v) { return 2 * v + 1; }             // mul, add

static std::vector<int> x, y;                    // the data of the block and its results

// kernel as the programmer writes it: if (x[tid] < 0) y = heavy(x); else y = light(x);
// The model repeats the write on every step of a side: each step stands for one instruction of that side.
void branch_warp(int first, int n, Counters& c) {
    Mask then_m{}, else_m{};
    run_warp([&](int tid, Counters&) {      // 1 step: the compare
        then_m[tid - first] = x[tid] < 0;   // the branch mask
        else_m[tid - first] = x[tid] >= 0; }, first, n, c);
    auto heavy = [&](int l) { y[first + l] = heavy_op(x[first + l]); };
    auto light = [&](int l) { y[first + l] = light_op(x[first + l]); };
    if (any(then_m))                        // THEN_STEPS = 4
        for (int s = 0; s < THEN_STEPS; ++s) step(then_m, c, heavy);
    if (any(else_m))                        // ELSE_STEPS = 2
        for (int s = 0; s < ELSE_STEPS; ++s) step(else_m, c, light);
}                                           // reconverge: all 8 lanes

static bool run_case(const char* name, const std::vector<int>& data, std::uint64_t want_steps,
                     std::uint64_t want_idle) {
    x = data;
    y.assign(x.size(), 0);
    Counters c;
    branch_warp(0, static_cast<int>(x.size()), c);
    bool same = true;                            // the masked run must equal the plain scalar if
    for (std::size_t i = 0; i < x.size(); ++i) {
        int want = x[i] < 0 ? heavy_op(x[i]) : light_op(x[i]);
        if (y[i] != want) same = false;
    }
    std::cout << name << "\n  x =";
    for (int v : x) std::cout << ' ' << v;
    std::cout << "\n  y =";
    for (int v : y) std::cout << ' ' << v;
    std::cout << "\n  steps = " << c.steps << ", idle_lane_steps = " << c.idle_lane_steps
              << (same ? ", results match the scalar if" : ", RESULTS DIFFER") << "\n";
    return same && c.steps == want_steps && c.idle_lane_steps == want_idle;
}

int main() {
    bool ok = true;
    ok = run_case("divergent warp: 4 lanes take each side, 1 + 4 + 2 steps", {-3, 5, -1, 7, 2, -6, 4, -2}, 7, 24) && ok;
    ok = run_case("all lanes negative: only the heavy side is issued, 1 + 4 steps", {-3, -5, -1, -7, -2, -6, -4, -2}, 5, 0) && ok;
    ok = run_case("no lane negative: only the light side is issued, 1 + 2 steps", {3, 5, 1, 7, 2, 6, 4, 2}, 3, 0) && ok;
    ok = run_case("one lane disagrees: the warp still pays both sides", {3, 5, 1, -7, 2, 6, 4, 2}, 7, 30) && ok;
    std::cout << "cost of a divergent branch = then + else, not the larger side\n";
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
