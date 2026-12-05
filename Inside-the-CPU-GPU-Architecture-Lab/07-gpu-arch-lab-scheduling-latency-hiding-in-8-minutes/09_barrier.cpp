// GPU Scheduling and Latency Hiding in 8 Minutes - slide 9: dependency stalls cannot be hidden
// Build: make 09_barrier
//
// The slide shows eligible_b(): with a barrier after every burst a warp that is ahead of the others is not
// eligible, so the SM finds nothing to swap in while the slowest load travels. This program runs four resident
// warps without and with the barrier and prints ticks, idle ticks and how busy the SM was.
#include <algorithm>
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

// ---- the slide ----
// A barrier: nobody starts burst k + 1 until every warp ended burst k.
bool eligible_b(const Warp& w, const std::vector<Warp>& board) {
    int most = 0;                      // most bursts still to do
    for (const Warp& o : board) most = std::max(most, o.bursts);
    return eligible(w) && w.bursts == most;   // ahead of the rest: wait
}
// four resident warps, no barrier:  406 ticks, SM busy 98 percent
// a barrier after every burst:      700 ticks, SM busy 57 percent

// ---- what the slide assumes ----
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

// tick() of slide 6 with one change: with barrier = true the scan asks eligible_b() instead of eligible()
bool tick(std::vector<Warp>& board, int now, Counters& c, bool barrier) {
    Warp* pick = nullptr;
    for (Warp& w : board) {                     // the scoreboard scan
        if (!pick && (barrier ? eligible_b(w, board) : eligible(w))) pick = &w;   // first eligible wins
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

// run_board() of slide 7, with the barrier switch passed on to tick()
Report run_board(std::vector<Warp>& board, bool barrier) {
    Report r;                        // int ticks, int busy, Counters c
    while (!all_done(board)) {
        if (tick(board, r.ticks, r.c, barrier)) ++r.busy;  // SM issued a step
        ++r.ticks;                                // if not: idle tick
    }
    return r;                        // utilization = busy / ticks
}

static void print_run(const char* name, const Report& r, std::size_t n_warps) {
    std::cout << name << r.ticks << " ticks, idle " << r.ticks - r.busy << ", SM busy " << 100 * r.busy / r.ticks
              << " percent, stall ticks per warp " << r.c.stalls / n_warps << "\n";
}

int main() {
    std::cout << "four resident warps, COMPUTE = " << COMPUTE << ", MEM_WAIT = " << MEM_WAIT << ", 50 bursts each\n\n";
    auto free_run = resident(4);
    auto with_barrier = resident(4);
    Report f = run_board(free_run, false);
    Report b = run_board(with_barrier, true);
    print_run("no barrier:                   ", f, free_run.size());
    print_run("a barrier after every burst:  ", b, with_barrier.size());

    std::cout << "\nsame work (" << f.c.steps << " and " << b.c.steps
              << " steps), same memory waits per warp, but with the\n"
              << "barrier the scoreboard has no eligible warp while the last load of each round travels:\n"
              << b.ticks - b.busy << " idle ticks instead of " << f.ticks - f.busy
              << ". A host sync is the same stall on a larger scale.\n";

    bool ok = f.c.steps == b.c.steps && b.ticks > f.ticks && f.c.stalls == b.c.stalls;
    if (!ok) std::cout << "error: the barrier changed the work instead of the waiting\n";
    return ok ? 0 : 1;
}
