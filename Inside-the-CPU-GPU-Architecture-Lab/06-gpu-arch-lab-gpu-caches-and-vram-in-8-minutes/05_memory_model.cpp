// GPU Caches and VRAM in 8 Minutes - slide 5: the memory model: load(addr, c)
// Build: make 05_memory_model
//
// The simulator from episode 2 (only the parts this file uses), then the memory model this episode adds.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iostream>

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

// ---- the memory model of this episode (slide 5), next to the simulator ----
struct Cache;
static bool holds(const Cache& k, std::uint64_t line);

constexpr std::uint64_t LINE = 64;       // one transaction moves a line
struct Cache {
    std::deque<std::uint64_t> lines;     // lines held, oldest first
    std::size_t capacity = 64;           // 64 lines = 4 KiB of cache
};
void load(Cache& k, std::uint64_t addr, Counters& c) {
    std::uint64_t line = addr / LINE;
    if (holds(k, line)) return;          // hit: no trip to VRAM
    ++c.mem_transactions;                // miss: one trip, one line
    if (k.lines.size() == k.capacity) k.lines.pop_front();
    k.lines.push_back(line);             // FIFO: the oldest line left
}

static bool holds(const Cache& k, std::uint64_t line) {
    return std::find(k.lines.begin(), k.lines.end(), line) != k.lines.end();
}

template <class Kernel>                          // run_block of episode 2 plus the stall count
void run_mem(Kernel kernel, int n_threads, Counters& c) {
    for (int first = 0; first < n_threads; first += WARP) {
        std::uint64_t before = c.mem_transactions;
        run_warp(kernel, first, n_threads, c);
        if (c.mem_transactions != before) ++c.stalls;    // a miss on any lane: the whole warp waited
    }
}

constexpr std::uint64_t BASE = 0x10000000;       // start of the float array in the modelled VRAM, line aligned
static std::uint64_t elem(int i) {               // address of float i
    return BASE + static_cast<std::uint64_t>(i) * sizeof(float);
}

int main() {
    Cache cache;
    Counters c;

    std::cout << "single loads: offset, line, result\n";
    const std::uint64_t probes[] = {BASE, BASE + 4, BASE + 60, BASE + 64, BASE};
    for (std::uint64_t addr : probes) {
        std::uint64_t before = c.mem_transactions;
        load(cache, addr, c);
        std::cout << "  +" << (addr - BASE) << "\tline " << (addr - BASE) / LINE << "\t"
                  << (c.mem_transactions == before ? "hit" : "miss: one transaction") << "\n";
    }

    std::cout << "\nFIFO eviction: touch 64 more lines, then come back to line 0\n";
    for (int i = 2; i < 66; ++i) load(cache, BASE + static_cast<std::uint64_t>(i) * LINE, c);
    std::uint64_t before_again = c.mem_transactions;
    load(cache, BASE, c);
    bool evicted = c.mem_transactions != before_again;
    std::cout << "  line 0 again: " << (evicted ? "miss, it was evicted" : "hit") << "\n"
              << "  lines held: " << cache.lines.size() << " of " << cache.capacity << "\n";

    std::cout << "\nrun_mem: 16 threads, thread tid reads float tid\n";
    Cache fresh;
    Counters k;
    auto kernel = [&](int tid, Counters& cc) { load(fresh, elem(tid), cc); };
    run_mem(kernel, 16, k);
    std::cout << "  warp steps " << k.steps << ", mem_transactions " << k.mem_transactions
              << ", stalled warp steps " << k.stalls << "\n";

    bool ok = evicted && cache.lines.size() == cache.capacity && k.steps == 2 && k.mem_transactions == 1 && k.stalls == 1;
    std::cout << (ok ? "model behaves as the slide says\n" : "MISMATCH with the slide\n");
    return ok ? 0 : 1;
}
