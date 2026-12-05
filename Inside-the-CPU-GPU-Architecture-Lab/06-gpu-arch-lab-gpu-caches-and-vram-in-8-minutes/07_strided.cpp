// GPU Caches and VRAM in 8 Minutes - slide 7: strided: one line per thread
// Build: make 07_strided
//
// The simulator from episode 2 (only the parts this file uses), the memory model of slide 5, then the slide.
// The table at the end repeats the run for other strides: the transactions follow the stride.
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

static void report(const char* name, int loads, const Counters& c) {
    std::uint64_t moved = c.mem_transactions * LINE;
    std::uint64_t used = static_cast<std::uint64_t>(loads) * sizeof(float);
    std::cout << name << "\n"
              << "  loads              " << loads << "\n"
              << "  mem_transactions   " << c.mem_transactions << "\n"
              << "  warp steps         " << c.steps << "\n"
              << "  stalled warp steps " << c.stalls << "\n"
              << "  bytes moved        " << moved << " for " << used << " bytes used\n";
}

int main() {
    // strided: thread tid reads float tid * 16, one line per thread
    Cache cache;                             // same cache, 1024 threads
    Counters c;
    auto kernel = [&](int tid, Counters& k) {
        load(cache, elem(tid * 16), k);      // stride: 16 floats = 64 bytes
    };
    run_mem(kernel, 1024, c);
    // 1024 loads, 1024 transactions: every load is a trip to VRAM
    // 128 warp steps, 128 stalled: no warp ever finds its line
    // 64 KiB moved for 4 KiB used: 16 times the traffic

    report("strided: a[tid * 16]", 1024, c);

    std::cout << "\nthe stride sets the traffic (1024 threads each time):\n";
    for (int stride : {1, 2, 4, 8, 16, 32}) {
        Cache cs;
        Counters k2;
        auto strided = [&](int tid, Counters& kk) { load(cs, elem(tid * stride), kk); };
        run_mem(strided, 1024, k2);
        std::cout << "  stride " << stride << "\ttransactions " << k2.mem_transactions << "\tstalled warp steps " << k2.stalls << "\n";
    }

    bool ok = c.mem_transactions == 1024 && c.steps == 128 && c.stalls == 128;
    std::cout << (ok ? "counters match the slide\n" : "MISMATCH with the slide\n");
    return ok ? 0 : 1;
}
