// Branch Divergence in 7 Minutes: When GPU Threads Disagree - slide 4: a masked step for the simulator
// Build: make 04_step_mask
//
// step(mask, c, fn) issues one instruction to the warp: active lanes run it, masked lanes are counted as idle.
#include <algorithm>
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

using Mask = std::array<bool, WARP>;                 // which lanes take the current step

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

static void print_mask(const char* name, const Mask& m) {
    std::cout << "  " << name << " =";
    for (bool b : m) std::cout << ' ' << (b ? 1 : 0);
    std::cout << "\n";
}

int main() {
    std::array<int, WARP> x{-3, 5, -1, 7, 2, -6, 4, -2};     // the warp of the slides
    std::array<int, WARP> y{};
    Mask all{}, then_m{}, none{};
    all.fill(true);
    for (std::size_t lane = 0; lane < x.size(); ++lane) then_m[lane] = x[lane] < 0;

    std::cout << "one warp, " << WARP << " lanes, x = -3 5 -1 7 2 -6 4 -2\n";
    print_mask("all   ", all);
    print_mask("then_m", then_m);

    Counters c;
    step(all, c, [&](int lane) { y[lane] = x[lane]; });       // every lane active
    std::cout << "step(all):    steps = " << c.steps << ", idle_lane_steps = " << c.idle_lane_steps << "\n";
    step(then_m, c, [&](int lane) { y[lane] = -x[lane]; });   // only the lanes with x < 0
    std::cout << "step(then_m): steps = " << c.steps << ", idle_lane_steps = " << c.idle_lane_steps
              << "  (4 lanes waited, the step was still issued)\n";

    std::cout << "y =";
    for (int v : y) std::cout << ' ' << v;
    std::cout << "  (masked lanes kept their old value)\n";
    std::cout << "any(then_m) = " << any(then_m) << ", any(none) = " << any(none)
              << ": a side nobody took is never issued\n";

    bool ok = c.steps == 2 && c.idle_lane_steps == 4 && y[0] == 3 && y[1] == 5 && any(then_m) && !any(none);
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
