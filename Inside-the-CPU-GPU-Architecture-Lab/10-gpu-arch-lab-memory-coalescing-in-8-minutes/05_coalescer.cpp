// Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions - slide 5: the model: coalesce(step)
// Build: make 05_coalescer
//
// The function of the slide turns the loads of one lockstep instruction into memory transactions. A load
// joins the current trip when it starts where the previous lane ended and the 64 byte burst is not full.
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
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

static std::vector<Load> lanes(std::uint64_t base, std::uint64_t stride, std::uint64_t bytes) {
    std::vector<Load> step;                      // one instruction: lane i loads base + stride * i
    for (std::uint64_t lane = 0; lane < static_cast<std::uint64_t>(WARP); ++lane) {
        step.push_back(Load{base + stride * lane, bytes});
    }
    return step;
}

int main() {
    struct Case { const char* name; std::vector<Load> step; std::uint64_t expect; };
    std::vector<Load> gap = lanes(0, 4, 4);
    gap[4].addr += 4;                            // lanes 4 to 7 moved one float up: one hole in the run
    for (std::size_t i = 5; i < gap.size(); ++i) gap[i].addr += 4;
    const Case cases[] = {
        {"8 floats, stride 4, base 0", lanes(0, 4, 4), 1},
        {"8 floats with one hole", gap, 2},
        {"8 floats, stride 16", lanes(0, 16, 4), 8},
        {"8 floats, stride 4, base 48", lanes(48, 4, 4), 2},
        {"8 doubles, stride 8, base 0", lanes(0, 8, 8), 1},
        {"8 blocks of 16 bytes", lanes(0, 16, 16), 2},
    };

    bool ok = true;
    std::cout << "coalesce(step): one instruction, " << WARP << " lanes, BURST = " << BURST << " bytes\n";
    for (const Case& k : cases) {
        std::uint64_t trips = coalesce(k.step);
        std::cout << "  " << std::left << std::setw(30) << k.name << std::right << std::setw(3) << trips
                  << (trips == 1 ? " trip\n" : " trips\n");
        ok = ok && trips == k.expect;
    }
    std::cout << "a hole opens a new trip; so does a 64 byte boundary; touching lanes share one\n\n";

    Bus bus;                                     // the same function behind the simulator from episode 2
    Counters c;
    auto kernel = [&](int tid, Counters&) {
        load(bus, tid, 4 * tid, 4);              // first load instruction: a[tid]
        load(bus, tid, 4096 + 8 * tid, 4);       // second load instruction: b[2 * tid]
    };
    std::cout << "run_coalesced(kernel, 32, bus, c): 4 warps, two load instructions per thread\n";
    run_coalesced(kernel, 32, bus, c);
    std::uint64_t steps = c.steps;
    std::uint64_t trips = take(bus, c, "a[tid] and b[2 * tid]");
    std::cout << "  " << steps << " warps: a[tid] costs 1 trip per warp, b[2 * tid] costs 8, so 4 * (1 + 8) = 36\n";
    std::cout << "at a typical 100 ns per trip that is about " << trips * 100 << " ns of waiting in this model\n";

    ok = ok && trips == 36 && steps == 4;
    if (!ok) std::cout << "error: the counters differ from the slide\n";
    return ok ? 0 : 1;
}
