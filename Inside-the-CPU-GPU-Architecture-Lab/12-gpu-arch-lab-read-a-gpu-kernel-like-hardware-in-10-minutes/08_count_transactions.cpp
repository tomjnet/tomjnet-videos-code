// Read a GPU Kernel Like Hardware in 10 Minutes - slide 8: question 3: memory traffic and coalescing
// Build: make 08_count_transactions
//
// The memory model on its own. A warp of eight lanes issues one load instruction; the model counts how
// many transactions that costs for three address patterns: neighbours (stride 1), strided (stride 2) and
// scattered. Then the two reductions of this episode are counted with it.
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

    // the memory model: one transaction per run of neighbouring
    // addresses issued by the same load instruction in the same step
    long long load(Counters& c, int site, int addr) {
        bool joins = c.steps == last_step[site]     // same warp step
                  && addr == last_addr[site] + 1;   // the next address
        if (!joins) ++c.mem_transactions;           // a new trip to VRAM
        last_step[site] = c.steps;
        last_addr[site] = addr;
        return cell[addr];
    }
    // interleaved: stride 2s, never joins. sequential: stride 1, joins

    void store(Counters& c, int addr, long long v) {         // same rule, site 2
        bool joins = c.steps == last_step[2] && addr == last_addr[2] + 1;
        if (!joins) ++c.mem_transactions;
        last_step[2] = c.steps;
        last_addr[2] = addr;
        cell[static_cast<std::size_t>(addr)] = v;
    }
};

static std::uint64_t one_warp(const char* name, const std::array<int, WARP>& addr) {
    Memory x(64);
    Counters c;
    long long total = 0;
    run_warp([&](int tid, Counters& k) { total += x.load(k, 0, addr[static_cast<std::size_t>(tid)]); }, 0, WARP, c);
    std::cout << "  " << name << ": " << c.mem_transactions << " transaction(s) for 8 loads (checksum " << total << ")\n";
    return c.mem_transactions;
}

int main() {
    std::cout << "one load instruction, one warp of 8 lanes:\n";
    std::uint64_t contiguous = one_warp("neighbours 0,1,2,3,4,5,6,7  ", {0, 1, 2, 3, 4, 5, 6, 7});
    std::uint64_t strided = one_warp("strided    0,2,4,6,8,10,12,14", {0, 2, 4, 6, 8, 10, 12, 14});
    std::uint64_t scattered = one_warp("scattered  5,40,2,63,17,9,30,1", {5, 40, 2, 63, 17, 9, 30, 1});

    constexpr int N = 64;
    std::cout << "\nthe two reductions, 64 threads:\n";
    std::uint64_t result[2] = {0, 0};
    for (int version = 0; version < 2; ++version) {
        Memory x(N);
        Counters c;
        int s = 1;
        auto add = [&](int tid, Counters& k) { x.store(k, tid, x.load(k, 0, tid) + x.load(k, 1, tid + s)); };
        if (version == 0) {
            for (s = 1; s < N; s *= 2) run_block_if([&](int tid) { return tid % (2 * s) == 0; }, add, N, c);
        } else {
            for (s = N / 2; s > 0; s /= 2) run_block_if([&](int tid) { return tid < s; }, add, N, c);
        }
        result[version] = c.mem_transactions;
        std::cout << "  " << (version == 0 ? "interleaved" : "sequential ") << ": " << c.mem_transactions
                  << " transactions for 126 loads and 63 stores\n";
    }
    std::cout << "\nsame data, same adds: only the addresses of neighbouring lanes changed\n";

    bool ok = contiguous == 1 && strided == 8 && scattered == 8 && result[0] == 189 && result[1] == 30;
    return ok ? 0 : 1;
}
