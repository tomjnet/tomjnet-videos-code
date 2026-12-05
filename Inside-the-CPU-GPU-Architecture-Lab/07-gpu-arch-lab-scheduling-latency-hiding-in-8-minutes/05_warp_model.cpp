// GPU Scheduling and Latency Hiding in 8 Minutes - slide 5: the model: a warp that computes, then loads
// Build: make 05_warp_model
//
// The slide shows the Warp struct and eligible(). This program walks one warp, alone on the SM, through its
// first 20 ticks and prints its state per tick, then finishes the run: the SM is busy COMPUTE ticks out of
// every COMPUTE + MEM_WAIT. The numbers are parameters of the model, not facts about any GPU: change them.
#include <cstdint>
#include <iostream>

// ---- the simulator from episode 2 (only the parts this file uses, names unchanged) ----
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

// ---- the slide ----
// A resident warp on the scoreboard: compute a little, then load.
constexpr int COMPUTE = 2;   // steps between two loads
constexpr int MEM_WAIT = 6;  // ticks one load to VRAM takes
struct Warp {
    int first_tid = 0;       // its lanes: first_tid .. first_tid + 7
    int bursts = 50;         // compute then load, fifty times
    int run = COMPUTE;       // steps left before the next load
    int wait = 0;            // ticks until the load returns
    int done_tick = 0;       // when its last load came back
};
bool eligible(const Warp& w) { return w.bursts > 0 && w.wait == 0; }

int main() {
    Warp w;                                      // one warp, alone on the SM
    Counters c;
    std::uint64_t lane_steps = 0;                // kernel calls: 8 lanes per step
    auto kernel = [&](int, Counters&) { ++lane_steps; };

    std::cout << "one warp alone: COMPUTE = " << COMPUTE << " steps, MEM_WAIT = " << MEM_WAIT << " ticks, "
              << w.bursts << " bursts\n";
    std::cout << "tick  state     run  wait  bursts left\n";
    int busy = 0;
    int now = 0;
    for (; w.bursts > 0; ++now) {
        const char* state = "stalled ";
        if (eligible(w)) {                       // the SM issues one lockstep step to it
            state = "compute ";
            run_warp(kernel, w.first_tid, WARP, c);
            ++busy;
            if (--w.run == 0) {                  // compute is over: the load leaves for VRAM
                w.run = COMPUTE;
                w.wait = MEM_WAIT;
                ++c.mem_transactions;
            }
        } else {                                 // the load is one tick closer; the SM has nothing to do
            ++c.stalls;
            if (--w.wait == 0 && --w.bursts == 0) w.done_tick = now;
        }
        if (now < 20) {
            std::cout << (now < 10 ? "   " : "  ") << now << "  " << state << "  " << w.run << "    " << w.wait
                      << "     " << w.bursts << "\n";
        }
    }
    std::cout << "  (the pattern repeats until the last load is back)\n\n";

    std::cout << "ticks " << now << ", busy " << busy << ", SM busy " << 100 * busy / now << " percent\n";
    std::cout << "c.steps = " << c.steps << ", c.mem_transactions = " << c.mem_transactions
              << ", c.stalls = " << c.stalls << ", lane steps = " << lane_steps << "\n";
    std::cout << "last load back at tick " << w.done_tick << ": the SM waited with its only warp "
              << c.stalls << " ticks\n";

    bool ok = busy * (COMPUTE + MEM_WAIT) == now * COMPUTE      // busy COMPUTE of every COMPUTE + MEM_WAIT ticks
              && c.steps * WARP == lane_steps && c.idle_lane_steps == 0;
    if (!ok) std::cout << "error: the model lost a step\n";
    return ok ? 0 : 1;
}
