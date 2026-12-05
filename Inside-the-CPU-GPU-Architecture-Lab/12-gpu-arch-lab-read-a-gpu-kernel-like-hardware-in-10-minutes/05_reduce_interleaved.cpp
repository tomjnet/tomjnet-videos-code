// Read a GPU Kernel Like Hardware in 10 Minutes - slide 5: first try: interleaved addressing
// Build: make 05_reduce_interleaved
//
// The parallel sum most people write first, run by the simulator from episode 2 (unchanged). The helper
// run_block_if turns the tid test into the active mask of each warp. The program prints, pass by pass,
// how many warps were issued and how many of their lanes idled: the live lanes are spread over every warp.
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>

// ---- the simulator, identical in every episode (only the parts this file uses) ----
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
// ---- end of the simulator ----

// ---- helper of this episode, built on run_warp: the test is the active mask of each warp ----
template <class Test, class Body>                // Test: bool(int tid), Body: void(int tid, Counters&)
void run_block_if(Test test, Body body, int n_threads, Counters& c) {
    for (int first = 0; first < n_threads; first += WARP) {
        Mask m{};
        bool any = false;
        for (int lane = 0; lane < WARP; ++lane) {
            int tid = first + lane;
            bool live = tid < n_threads && test(tid);
            m[static_cast<std::size_t>(lane)] = live;
            any = any || live;
        }
        if (!any) continue;                      // every lane agrees to skip: the warp is not issued
        run_warp([&](int tid, Counters& k) {
            if (m[static_cast<std::size_t>(tid - first)]) body(tid, k);
            else ++k.idle_lane_steps;            // masked off, but the warp still ran the step
        }, first, n_threads, c);
    }
}

// ---- global memory model of this episode: counts transactions, not loads ----
struct Memory {
    std::vector<long long> cell;
    std::array<std::uint64_t, 3> last_step{};    // per site: 0 and 1 are the two loads, 2 is the store
    std::array<int, 3> last_addr{};

    explicit Memory(int n) : cell(static_cast<std::size_t>(n)) {
        last_step.fill(std::numeric_limits<std::uint64_t>::max());
        last_addr.fill(-2);
        for (int i = 0; i < n; ++i) cell[static_cast<std::size_t>(i)] = (i * 7) % 10 + 1;
    }

    long long load(Counters& c, int site, int addr) {
        bool joins = c.steps == last_step[site]     // same warp step
                  && addr == last_addr[site] + 1;   // the next address
        if (!joins) ++c.mem_transactions;           // a new trip to VRAM
        last_step[site] = c.steps;
        last_addr[site] = addr;
        return cell[addr];
    }

    void store(Counters& c, int addr, long long v) {         // same rule, site 2
        bool joins = c.steps == last_step[2] && addr == last_addr[2] + 1;
        if (!joins) ++c.mem_transactions;
        last_step[2] = c.steps;
        last_addr[2] = addr;
        cell[static_cast<std::size_t>(addr)] = v;
    }
};

int main() {
    constexpr int N = 64;                        // one block of 64 threads, 8 warps of 8 lanes
    Memory x(N);
    long long expected = 0;
    for (long long v : x.cell) expected += v;
    Counters c;
    int s = 1;

    std::cout << "pass  stride  warps issued  idle lane steps  transactions\n";
    Counters before;
    auto print_pass = [&](int pass) {
        std::cout << "  " << pass << "\t" << s << "\t" << (c.steps - before.steps) << "\t\t"
                  << (c.idle_lane_steps - before.idle_lane_steps) << "\t\t"
                  << (c.mem_transactions - before.mem_transactions) << "\n";
        before = c;
    };
    int pass_no = 0;

    // parallel sum, first try: the simulator from episode 2 runs it
    // pass with stride s: thread tid adds x[tid + s] into x[tid]
    auto test = [&](int tid) { return tid % (2 * s) == 0; };
    auto add = [&](int tid, Counters& k) {
        x.store(k, tid, x.load(k, 0, tid) + x.load(k, 1, tid + s));
    };
    for (s = 1; s < N; s *= 2) {                    // log2(N) passes
        run_block_if(test, add, N, c);              // barrier after each
        print_pass(++pass_no);
    }
    // run_block_if: run_warp with the test as the active mask; lanes
    // that fail it idle, a warp where every lane fails is not issued
    // cost: live lanes spread over every warp, loads 2s apart

    std::uint64_t lane_steps = c.steps * WARP;
    std::cout << "\ntotal: " << c.steps << " warp steps = " << lane_steps << " lane steps, "
              << c.idle_lane_steps << " of them idle, " << c.mem_transactions << " memory transactions\n";
    std::cout << "sum = " << x.cell[0] << " (expected " << expected << ")\n";
    return x.cell[0] == expected ? 0 : 1;
}
