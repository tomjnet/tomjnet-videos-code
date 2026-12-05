// GPU Scheduling and Latency Hiding in 8 Minutes - slide 6: one tick of the scheduler
// Build: make 06_scheduler_tick
//
// The slide shows tick(). This program prints the scoreboard tick by tick, first with one resident warp and
// then with four: C = the warp got the step, s = stalled on memory, r = eligible but not picked this tick.
// With one warp the SM idles while the load travels; with four, a stalled warp is swapped for an eligible one.
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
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

// ---- the slide ----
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

// 24 ticks of a scoreboard of n resident warps, one text row per warp plus the SM row; returns the busy ticks
static int trace(int n_warps) {
    constexpr int TICKS = 24;
    std::vector<Warp> board(static_cast<std::size_t>(n_warps));
    for (std::size_t i = 0; i < board.size(); ++i) board[i].first_tid = static_cast<int>(i) * WARP;

    std::vector<std::string> rows(board.size());
    std::string sm;
    Counters c;
    int busy = 0;
    for (int now = 0; now < TICKS; ++now) {
        int expect = -1;                         // the scan rule of tick(): the first eligible warp
        std::vector<char> state;
        for (std::size_t i = 0; i < board.size(); ++i) {
            if (expect < 0 && eligible(board[i])) expect = static_cast<int>(i);
            state.push_back(board[i].wait > 0 ? 's' : 'r');
        }
        bool issued = tick(board, now, c);
        char who = '.';
        for (std::size_t i = 0; i < board.size(); ++i) {
            bool picked = issued && static_cast<int>(i) == expect;
            rows[i] += picked ? 'C' : state[i];
            if (picked) who = static_cast<char>('0' + expect);
        }
        sm += who;
        if (issued) ++busy;
    }
    std::cout << n_warps << " resident warp" << (n_warps == 1 ? "" : "s") << ", first " << TICKS << " ticks\n";
    for (std::size_t i = 0; i < rows.size(); ++i) std::cout << "  warp " << i << "  " << rows[i] << "\n";
    std::cout << "  SM      " << sm << "   ('.' = idle tick)\n";
    std::cout << "  busy " << busy << " of " << TICKS << " ticks, c.steps = " << c.steps
              << ", c.mem_transactions = " << c.mem_transactions << ", c.stalls = " << c.stalls << "\n\n";
    return busy;
}

int main() {
    std::cout << "C = got the step, s = stalled on memory, r = eligible but not picked\n\n";
    int alone = trace(1);
    int four = trace(4);
    std::cout << "the loads of different warps count down in the same tick: memory works in parallel with the\n"
              << "execution units, so the SM always finds an eligible warp once four are resident\n";

    bool ok = alone == 6 && four == 24;          // 2 of every 8 ticks alone; every tick with four
    if (!ok) std::cout << "error: unexpected busy counts " << alone << " and " << four << "\n";
    return ok ? 0 : 1;
}
