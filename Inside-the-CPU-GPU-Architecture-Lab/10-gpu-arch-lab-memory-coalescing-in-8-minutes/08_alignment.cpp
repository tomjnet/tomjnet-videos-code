// Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 8: alignment is a separate condition
// Build: make 08_alignment
//
// The same stride 1 kernel, run with different base addresses. Coalescing is about the distance between
// lanes; alignment is about where the run starts, because a transaction never crosses a 64 byte boundary.
#include <cstddef>
#include <cstdint>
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

int main() {
    Bus bus;
    Counters c;

    // the same contiguous kernel: only the base address of a[] moves
    auto at = [&](std::uint64_t base) {
        return [&bus, base](int tid, Counters&) {
            load(bus, tid, base + 4 * tid, 4);   // a[tid], stride 1
        };
    };
    std::cout << "32 threads read a[tid], stride 1; only the base address of a[] changes\n";
    run_coalesced(at(0), 32, bus, c);  // base on a 64 line: 4 transactions
    std::uint64_t t_aligned = take(bus, c, "base 0");
    run_coalesced(at(4), 32, bus, c);  // 4 bytes off:       6 transactions
    std::uint64_t t_off = take(bus, c, "base 4");
    // a run that crosses a 64 byte boundary is cut in two

    std::cout << "\nbase sweep: a warp covers 32 bytes, so it fits a burst only from base 0 or base 32\n";
    bool ok = true;
    for (std::uint64_t base = 0; base < 64; base += 8) {
        run_coalesced(at(base), 32, bus, c);
        std::string name = "base " + std::to_string(base);
        std::uint64_t trips = take(bus, c, name.c_str());
        ok = ok && trips == (base % 32 == 0 ? 4u : 6u);
    }

    std::uint64_t header = 20;                   // a 20 byte header in front of the data: the usual culprit
    std::uint64_t padded = (header + BURST - 1) / BURST * BURST;
    std::cout << "\na " << header << " byte header in front of the data, then the same header padded to " << padded << "\n";
    run_coalesced(at(header), 32, bus, c);
    std::uint64_t t_header = take(bus, c, "base 20");
    run_coalesced(at(padded), 32, bus, c);
    std::uint64_t t_padded = take(bus, c, "base 64");
    std::cout << "perfect stride in every row: alignment is a second, separate condition\n";

    ok = ok && t_aligned == 4 && t_off == 6 && t_header == 6 && t_padded == 4;
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
