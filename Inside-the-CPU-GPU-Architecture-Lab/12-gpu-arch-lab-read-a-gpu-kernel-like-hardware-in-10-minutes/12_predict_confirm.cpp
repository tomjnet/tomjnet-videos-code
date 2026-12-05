// Read a GPU Kernel Like Hardware in 10 Minutes - slide 12: predict, then let the counters confirm
// Build: make 12_predict_confirm
//
// The three versions of the parallel sum on the same 64 values, run by the simulator from episode 2
// (unchanged). The prediction is written first, from reading the code; the counters then confirm it.
// The program exits 1 if a sum differs or a counter is not the one the slide shows.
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

constexpr int N = 64;                            // one block of 64 threads, 8 warps of 8 lanes

static Counters reduce_interleaved(Memory& x) {
    Counters c;
    int s = 1;
    auto add = [&](int tid, Counters& k) { x.store(k, tid, x.load(k, 0, tid) + x.load(k, 1, tid + s)); };
    for (s = 1; s < N; s *= 2) run_block_if([&](int tid) { return tid % (2 * s) == 0; }, add, N, c);
    return c;
}

static Counters reduce_sequential(Memory& x) {
    Counters c;
    int s = 1;
    auto add = [&](int tid, Counters& k) { x.store(k, tid, x.load(k, 0, tid) + x.load(k, 1, tid + s)); };
    for (s = N / 2; s > 0; s /= 2) run_block_if([&](int tid) { return tid < s; }, add, N, c);
    return c;
}

static Counters reduce_shared(Memory& x) {
    Counters c;
    int s = 1;
    std::array<long long, N> tile{};             // shared memory of the block
    run_block([&](int tid, Counters& k) { tile[static_cast<std::size_t>(tid)] = x.load(k, 0, tid); }, N, c);
    auto add = [&](int tid, Counters&) {
        tile[static_cast<std::size_t>(tid)] += tile[static_cast<std::size_t>(tid + s)];
    };
    for (s = N / 2; s > 0; s /= 2) run_block_if([&](int tid) { return tid < s; }, add, N, c);
    x.store(c, 0, tile[0]);
    return c;
}

static void report(const char* name, const Counters& c) {
    std::cout << "  " << name << ": steps " << c.steps << ", idle lane steps " << c.idle_lane_steps
              << ", memory transactions " << c.mem_transactions << "\n";
}

int main() {
    Memory x1(N), x2(N), x3(N);
    long long expected = 0;
    for (long long v : x1.cell) expected += v;

    std::cout << "prediction: memory bound (0.125 ops per byte), divergent test, strided loads, then PCIe\n\n";

    // prediction from the checklist, before any counter is read:
    //   divergence and strided loads hurt first, then the PCIe upload
    Counters a = reduce_interleaved(x1);            // first try
    Counters b = reduce_sequential(x2);             // shape fixed
    Counters d = reduce_shared(x3);                 // plus reuse
    report("interleaved", a);       // steps 31  idle 185  transactions 189
    report("sequential", b);        // steps 10  idle  17  transactions  30
    report("shared tile", d);       // steps 18  idle  17  transactions   9
    // same sum, 63 adds each time: only the hardware journey changed

    std::cout << "\nsums: " << x1.cell[0] << ", " << x2.cell[0] << ", " << x3.cell[0] << " (expected " << expected << ")\n";
    std::cout << "lane utilization: " << 100 * 63 / (a.steps * WARP) << "% interleaved, "
              << 100 * 63 / (b.steps * WARP) << "% sequential\n";

    bool sums = x1.cell[0] == expected && x2.cell[0] == expected && x3.cell[0] == expected;
    bool counters = a.steps == 31 && a.idle_lane_steps == 185 && a.mem_transactions == 189
                 && b.steps == 10 && b.idle_lane_steps == 17 && b.mem_transactions == 30
                 && d.steps == 18 && d.idle_lane_steps == 17 && d.mem_transactions == 9;
    std::cout << (sums && counters ? "confirmed: the counters match the prediction\n" : "error: a counter or a sum is off\n");
    return sums && counters ? 0 : 1;
}
