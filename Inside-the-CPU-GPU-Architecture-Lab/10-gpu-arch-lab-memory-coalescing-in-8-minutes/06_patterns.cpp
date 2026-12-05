// Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 6: contiguous, strided, scattered
// Build: make 06_patterns
//
// Three kernels with one load per thread, 32 threads, 4 warps of 8 lanes. Only the way tid becomes an
// address differs, and that alone decides the number of memory transactions.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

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

// the coalescer of slide 5
constexpr std::uint64_t BURST = 64;    // most bytes in one transaction
struct Load { std::uint64_t addr, bytes; };
// the loads one instruction issued, in lane order, become trips
std::uint64_t coalesce(const std::vector<Load>& step) {
    std::uint64_t trips = 0, end = 0, limit = 0;
    for (const Load& l : step) {
        bool joins = trips && l.addr == end && end < limit;
        if (!joins) { ++trips; limit = (l.addr / BURST + 1) * BURST; }
        end = l.addr + l.bytes;        // the next lane must start here
    }
    return trips;                      // 8 lanes: 1 at best, 8 at worst
}

struct Bus {                                     // what one warp asked of memory, grouped by instruction
    std::vector<std::vector<Load>> steps;        // steps[k]: the k-th load of every lane, in lane order
    int cur_tid = -1;                            // the lane that is issuing loads right now
    std::size_t k = 0;                           // which load instruction of the kernel comes next
    std::uint64_t loads = 0;                     // every load, coalesced or not
};

static void load(Bus& b, int tid, std::uint64_t addr, std::uint64_t bytes) {
    if (tid != b.cur_tid) { b.cur_tid = tid; b.k = 0; }      // a new lane starts again at its first load
    if (b.k == b.steps.size()) b.steps.emplace_back();
    b.steps[b.k++].push_back(Load{addr, bytes});
    ++b.loads;
}

template <class Kernel>                          // run_block of the simulator, plus the coalescer after every warp
void run_coalesced(Kernel kernel, int n_threads, Bus& bus, Counters& c) {
    for (int first = 0; first < n_threads; first += WARP) {
        run_warp(kernel, first, n_threads, c);
        for (const std::vector<Load>& step : bus.steps) c.mem_transactions += coalesce(step);
        bus.steps.clear();                       // the next warp issues its own instructions
        bus.cur_tid = -1;
    }
}

static std::uint64_t take(Bus& bus, Counters& c, const char* name) {   // print one run, then reset the counters
    std::uint64_t trips = c.mem_transactions;
    std::cout << "  " << std::left << std::setw(26) << name << std::right << std::setw(4) << bus.loads << " loads"
              << std::setw(5) << trips << " transactions\n";
    bus.loads = 0;
    c = Counters{};
    return trips;
}

constexpr int WIDTH = 32;                        // a row of the 2D array: a[tid * WIDTH] walks down a column

int main() {
    int index[32];                               // a fixed shuffle: the same gather on every toolchain
    for (int i = 0; i < 32; ++i) index[i] = (i * 13) % 32;
    Counters c;

    Bus bus;                // float a[]: element i sits at address 4 * i
    auto contiguous = [&](int tid, Counters&) {
        load(bus, tid, 4 * tid, 4);            // a[tid]
    };
    auto strided = [&](int tid, Counters&) {
        load(bus, tid, 4 * (tid * WIDTH), 4);  // a[tid * WIDTH], a column
    };
    auto scattered = [&](int tid, Counters&) {
        load(bus, tid, 4 * index[tid], 4);     // a[index[tid]], a gather
    };
    std::cout << "32 threads, one float per thread, " << WARP << " lanes per warp\n";
    run_coalesced(contiguous, 32, bus, c); // 32 loads,  4 transactions
    std::uint64_t t_contiguous = take(bus, c, "a[tid]");
    run_coalesced(strided, 32, bus, c);    // 32 loads, 32; scattered too
    std::uint64_t t_strided = take(bus, c, "a[tid * WIDTH]");
    run_coalesced(scattered, 32, bus, c);
    std::uint64_t t_scattered = take(bus, c, "a[index[tid]]");
    std::cout << "the same 128 bytes every time: " << t_strided / t_contiguous << " times the trips\n\n";

    std::cout << "stride sweep, a[tid * s]: any hole between two lanes breaks the run\n";
    bool ok = true;
    for (int s : {1, 2, 4, 16}) {
        auto kernel = [&](int tid, Counters&) { load(bus, tid, 4 * (tid * s), 4); };
        run_coalesced(kernel, 32, bus, c);
        std::uint64_t trips = take(bus, c, ("s = " + std::to_string(s)).c_str());
        ok = ok && trips == (s == 1 ? 4u : 32u);
    }

    std::cout << "\nthe gather again, after sorting the index table\n";
    std::sort(index, index + 32);                // the 32 picks are dense, so sorted they are 0, 1, 2 and so on
    run_coalesced(scattered, 32, bus, c);
    std::uint64_t t_sorted = take(bus, c, "a[index[tid]], sorted");
    std::cout << "sorting helps only because these picks are dense: sparse picks stay apart when sorted\n";

    ok = ok && t_contiguous == 4 && t_strided == 32 && t_scattered == 32 && t_sorted == 4;
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
