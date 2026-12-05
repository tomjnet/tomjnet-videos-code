// Read a GPU Kernel Like Hardware in 10 Minutes - slide 9: question 4: reuse in shared memory
// Build: make 09_reduce_shared
//
// Every pass of a reduction reads what the previous pass wrote, so the block loads its slice once into a
// tile of shared memory (local memory on AMD hardware and in OpenCL) and reduces on chip. Global memory
// sees one coalesced load per warp and one store of the result.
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
    auto test = [&](int tid) { return tid < s; };   // sequential addressing, as on slide 7

    // reuse: one coalesced load per warp fills the shared memory of
    // the block, then every pass runs on chip: no VRAM traffic
    std::array<long long, N> tile{};                // shared, per block
    auto fill = [&](int tid, Counters& k) {
        tile[tid] = x.load(k, 0, tid);              // N / WARP transactions
    };
    run_block(fill, N, c);
    auto add = [&](int tid, Counters&) { tile[tid] += tile[tid + s]; };
    for (s = N / 2; s > 0; s /= 2)
        run_block_if(test, add, N, c);              // zero transactions
    x.store(c, 0, tile[0]);                         // one result per block

    std::cout << "shared tile of " << sizeof(tile) << " bytes for a block of " << N << " threads\n";
    std::cout << "warp steps " << c.steps << " (8 to fill the tile, 10 to reduce it), idle lane steps "
              << c.idle_lane_steps << "\n";
    std::cout << "memory transactions " << c.mem_transactions << " (8 coalesced loads and 1 store; it was 30 without the tile)\n";
    std::cout << "sum = " << x.cell[0] << " (expected " << expected << ")\n";
    std::cout << "the price: the tile is per block and on chip, so it caps occupancy (see 10_occupancy)\n";
    return (x.cell[0] == expected && c.mem_transactions == 9) ? 0 : 1;
}
