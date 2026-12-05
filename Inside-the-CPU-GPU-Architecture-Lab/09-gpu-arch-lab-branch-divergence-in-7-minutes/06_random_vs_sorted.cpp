// Branch Divergence in 7 Minutes: When GPU Threads Disagree - slide 6: random data against sorted data
// Build: make 06_random_vs_sorted
//
// 512 threads in 64 warps run the same branchy kernel on the same values, first in random order, then sorted.
// The counters are a model, not a timing: they are the same on every machine.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iomanip>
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

constexpr int N = 512;                           // threads in the block: 64 warps
static std::vector<int> x(N), y(N);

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

static double utilization(const Counters& c) {   // useful lane steps over issued lane steps
    double lanes = double(c.steps) * WARP;
    return 100.0 * (lanes - double(c.idle_lane_steps)) / lanes;
}

static long long checksum() {                    // order independent: the sorted run must do the same work
    long long sum = 0;
    for (int v : y) sum += v;
    return sum;
}

static void report(const char* name, const Counters& c) {
    std::cout << std::left << std::setw(8) << name << std::right << std::setw(8) << c.steps << std::setw(18)
              << c.idle_lane_steps << std::setw(12) << std::fixed << std::setprecision(1) << utilization(c)
              << " percent\n";
}

int main() {
    std::mt19937 rng(42);                        // fixed seed: two runs and two toolchains do the same work
    for (int& v : x) v = static_cast<int>(rng() % 199u) - 99;
    long long below = std::count_if(x.begin(), x.end(), [](int v) { return v < 0; });

    Counters rnd, srt;                      // x: 512 values, 254 below 0
    for (int f = 0; f < N; f += WARP) branch_warp(f, N, rnd);
    long long sum_random = checksum();
    std::sort(x.begin(), x.end());          // fix one: the warps agree
    for (int f = 0; f < N; f += WARP) branch_warp(f, N, srt);
    long long sum_sorted = checksum();
    // random: 448 steps, 1540 idle lane steps: 7 steps in every warp
    // sorted: 258 steps,   20 idle lane steps: one warp still disagrees
    // lane utilization: 57 percent against 99 percent, same useful work

    std::cout << N << " threads, " << N / WARP << " warps, " << below << " values below 0\n\n";
    std::cout << "order      steps   idle_lane_steps   lane utilization\n";
    report("random", rnd);
    report("sorted", srt);
    std::uint64_t useful_rnd = rnd.steps * WARP - rnd.idle_lane_steps;
    std::uint64_t useful_srt = srt.steps * WARP - srt.idle_lane_steps;
    std::cout << "\nuseful lane steps: " << useful_rnd << " against " << useful_srt << " (the same work)\n";
    std::cout << "steps issued: " << std::setprecision(2) << double(rnd.steps) / double(srt.steps)
              << " times fewer after sorting; only the boundary warp still diverges\n";
    std::cout << "checksum of y: " << sum_random << " against " << sum_sorted << "\n";

    bool ok = below == 254 && rnd.steps == 448 && rnd.idle_lane_steps == 1540 && srt.steps == 258 &&
              srt.idle_lane_steps == 20 && useful_rnd == useful_srt && sum_random == sum_sorted;
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
