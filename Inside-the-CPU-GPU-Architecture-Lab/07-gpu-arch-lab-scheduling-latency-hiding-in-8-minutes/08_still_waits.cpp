// GPU Scheduling and Latency Hiding in 8 Minutes - slide 8: each warp still waits as long
// Build: make 08_still_waits
//
// The slide runs the scoreboard with one warp and with four and prints what a single warp sees: its stall
// ticks and its finish tick are the same in both runs. The latency is hidden, not reduced. A third run with
// eight resident warps shows the other side: past the break even the late warps queue for the SM.
#include <array>
#include <cstddef>
#include <cstdint>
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

// ---- what the slide assumes: tick() of slide 6 and run_board() of slide 7 ----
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
    std::cout << "the four numbers of the slide: stall ticks per warp alone and with four resident,\n"
              << "then the finish tick of warp 0 alone and with four resident\n";

    // ---- the slide ----
    // What one warp sees: its own stall ticks and its finish tick.
    auto alone = resident(1);              // one warp on the scoreboard
    auto four = resident(4);               // four resident warps
    Report a = run_board(alone);           // 400 ticks, SM busy 25 percent
    Report f = run_board(four);            // 406 ticks, SM busy 98 percent
    std::cout << a.c.stalls / 1 << "\n";   // 300 stall ticks per warp
    std::cout << f.c.stalls / 4 << "\n";   // 300 again: hidden, not reduced
    std::cout << alone[0].done_tick << "\n";   // 399
    std::cout << four[0].done_tick << "\n";    // 399: not one tick sooner
    // four times the work in about the same time: throughput, not latency

    std::cout << "\nalone:          " << a.ticks << " ticks, SM busy " << 100 * a.busy / a.ticks << " percent, "
              << a.c.steps << " steps of work\n";
    std::cout << "four resident:  " << f.ticks << " ticks, SM busy " << 100 * f.busy / f.ticks << " percent, "
              << f.c.steps << " steps of work\n";

    auto eight = resident(8);              // past the break even
    Report e = run_board(eight);
    std::cout << "eight resident: " << e.ticks << " ticks, SM busy " << 100 * e.busy / e.ticks << " percent, "
              << e.c.steps << " steps of work\n";
    std::cout << "  finish ticks:";
    for (const Warp& w : eight) std::cout << " " << w.done_tick;
    std::cout << "\n  stall ticks per warp: " << e.c.stalls / 8
              << " (memory waits only; the late warps also waited for a free step)\n";
    std::cout << "\nfour warps: four times the work, nobody finished sooner. eight warps: same throughput as four,\n"
              << "and half of them finish about twice as late.\n";

    bool ok = a.c.stalls == f.c.stalls / 4 && alone[0].done_tick == four[0].done_tick &&
              f.c.steps == 4 * a.c.steps && eight[7].done_tick > four[3].done_tick;
    if (!ok) std::cout << "error: the model does not hide latency the way the slide says\n";
    return ok ? 0 : 1;
}
