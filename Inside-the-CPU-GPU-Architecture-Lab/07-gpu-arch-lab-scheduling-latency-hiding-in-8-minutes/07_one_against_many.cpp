// GPU Scheduling and Latency Hiding in 8 Minutes - slide 7: one resident warp against many
// Build: make 07_one_against_many
//
// The slide shows run_board(). This program runs the same work per warp with 1, 2, 4 and 8 resident warps and
// prints how busy the SM was. The break even is 1 + MEM_WAIT / COMPUTE resident warps: past it, no gain.
// One honest limit of the model: any number of loads may overlap, while real memory has a finite bandwidth.
#include <array>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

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

// ---- the model of slide 5 ----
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

// ---- what the slide assumes: the helpers and tick() of slide 6 ----
constexpr int N_THREADS = 8 * WARP;              // room for eight resident warps: no padded lanes in this episode
static std::array<std::uint64_t, N_THREADS> g_work{};   // steps each thread really ran

static void kernel(int tid, Counters&) { ++g_work[static_cast<std::size_t>(tid)]; }

static void start_load(Warp& w, Counters& c) {   // the load leaves for VRAM: the warp is stalled from now on
    w.run = COMPUTE;
    w.wait = MEM_WAIT;
    ++c.mem_transactions;
}

static void land(Warp& w, int now) {             // the load is one tick closer; after the last one the warp is done
    if (--w.wait == 0 && --w.bursts == 0) w.done_tick = now;
}

// One tick of the SM: one eligible warp gets a step, loads count down.
bool tick(std::vector<Warp>& board, int now, Counters& c) {
    Warp* pick = nullptr;
    for (Warp& w : board) {                     // the scoreboard scan
        if (!pick && eligible(w)) pick = &w;    // first eligible wins
        else if (w.wait > 0) { ++c.stalls; land(w, now); }
    }
    if (!pick) return false;                    // all stalled: SM idles
    run_warp(kernel, pick->first_tid, N_THREADS, c);   // one step
    if (--pick->run == 0) start_load(*pick, c); // now it stalls on VRAM
    return true;
}

struct Report {                                  // what one run of a scoreboard cost
    int ticks = 0;                               // total ticks until every warp was done
    int busy = 0;                                // ticks in which the SM issued a step
    Counters c;
};

static bool all_done(const std::vector<Warp>& board) {
    for (const Warp& w : board) if (w.bursts > 0) return false;
    return true;
}

static std::vector<Warp> resident(int n_warps) { // a scoreboard of n resident warps, 8 threads each
    std::vector<Warp> board(static_cast<std::size_t>(n_warps));
    for (std::size_t i = 0; i < board.size(); ++i) board[i].first_tid = static_cast<int>(i) * WARP;
    return board;
}

// ---- the slide ----
// Run a scoreboard until all work is done: busy ticks against total.
Report run_board(std::vector<Warp>& board) {
    Report r;                        // int ticks, int busy, Counters c
    while (!all_done(board)) {
        if (tick(board, r.ticks, r.c)) ++r.busy;  // SM issued a step
        ++r.ticks;                                // if not: idle tick
    }
    return r;                        // utilization = busy / ticks
}

int main() {
    const int break_even = 1 + MEM_WAIT / COMPUTE;
    std::cout << "COMPUTE = " << COMPUTE << " steps, MEM_WAIT = " << MEM_WAIT << " ticks, 50 bursts per warp\n";
    std::cout << "break even: 1 + MEM_WAIT / COMPUTE = " << break_even << " resident warps\n\n";
    std::cout << "resident  ticks  busy  idle  SM busy  steps per 100 ticks\n";

    bool ok = true;
    double last_util = 0.0;
    for (int n : {1, 2, 4, 8}) {
        g_work.fill(0);
        std::vector<Warp> board = resident(n);
        Report r = run_board(board);
        double util = 100.0 * r.busy / r.ticks;
        std::cout << std::setw(8) << n << std::setw(7) << r.ticks << std::setw(6) << r.busy << std::setw(6)
                  << r.ticks - r.busy << std::setw(8) << std::fixed << std::setprecision(1) << util << std::setw(12)
                  << 100.0 * static_cast<double>(r.c.steps) / r.ticks << "\n";

        // same work, same answer: every thread of every resident warp ran COMPUTE * 50 steps, the rest none
        for (int tid = 0; tid < N_THREADS; ++tid) {
            std::uint64_t expected = tid < n * WARP ? static_cast<std::uint64_t>(COMPUTE) * 50 : std::uint64_t{0};
            if (g_work[static_cast<std::size_t>(tid)] != expected) ok = false;
        }
        if (n == 1 && r.busy * (COMPUTE + MEM_WAIT) != r.ticks * COMPUTE) ok = false;   // exactly 25 percent
        if (util + 1e-9 < last_util) ok = false;                                         // never gets worse here
        last_util = util;
    }
    std::cout << "\nup to " << break_even << " resident warps every new warp fills idle ticks; past it the stall is\n"
              << "already hidden and the extra warps only wait for a free step\n";
    if (!ok) std::cout << "error: a thread lost or gained steps\n";
    return ok ? 0 : 1;
}
