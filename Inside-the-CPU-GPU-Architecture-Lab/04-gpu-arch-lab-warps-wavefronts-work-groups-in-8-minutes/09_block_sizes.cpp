// Warps, Wavefronts and Work Groups in 8 Minutes - slide 9: block size against warp size
// Build: make 09_block_sizes
//
// The same 1920 x 1080 image with four block shapes. Two kinds of waste are counted: padded threads at the
// image edge (the grid is rounded up) and empty lanes in the last warp of every block (the block is not a
// multiple of the warp). The simulator then runs one 10 x 10 block to show the empty lanes as a counter.
#include <cstdint>
#include <initializer_list>
#include <iomanip>
#include <iostream>

// the simulator from episode 2 (only the parts this file uses)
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

template <class Kernel>                          // a block of threads is cut into warps
void run_block(Kernel kernel, int n_threads, Counters& c) {
    for (int first = 0; first < n_threads; first += WARP) run_warp(kernel, first, n_threads, c);
}

struct Dim2 { int x; int y; };

static Dim2 blocks_for(Dim2 image, Dim2 block) {              // slide 3
    return { (image.x + block.x - 1) / block.x, (image.y + block.y - 1) / block.y };
}

static const Dim2 image{1920, 1080};
static const int lanes = 32;

static void report(Dim2 b, Dim2 g, int warps, int empty) {
    long long blocks = 1LL * g.x * g.y;
    long long padded = blocks * b.x * b.y - 1LL * image.x * image.y;   // edge threads that fail the bounds test
    long long empty_total = blocks * empty;                            // lanes that never held a thread
    long long lane_slots = blocks * warps * lanes;
    std::cout << "  " << std::setw(2) << b.x << " x " << std::setw(2) << b.y << "  grid " << std::setw(3) << g.x << " x "
              << std::setw(3) << g.y << "  warps per block " << std::setw(2) << warps << "  empty lanes per block "
              << std::setw(2) << empty << "  padded threads " << std::setw(6) << padded << "  lanes without work "
              << std::fixed << std::setprecision(1)
              << 100.0 * static_cast<double>(padded + empty_total) / static_cast<double>(lane_slots) << " percent\n";
}

int main() {
    std::cout << "image " << image.x << " x " << image.y << ", " << lanes << " lanes per warp (NVIDIA, for example)\n";

    // same image, four block shapes, 32 lanes (NVIDIA, for example)
    for (Dim2 b : {Dim2{8, 8}, Dim2{10, 10}, Dim2{16, 16}, Dim2{32, 32}}) {
        Dim2 g = blocks_for(image, b);             // ceil division
        int per_block = b.x * b.y;
        int warps = (per_block + lanes - 1) / lanes;
        int empty = warps * lanes - per_block;     // lanes with no thread
        report(b, g, warps, empty);
    }
    // 10 x 10: no padded thread, yet 4 warps and 28 empty lanes per block
    // 16 x 16: 8 full warps, threads per block is a multiple of the warp

    std::cout << "\nthe same effect in the model (" << WARP << " lanes): one block of 100 threads\n";
    Counters c;
    std::uint64_t ran = 0;
    run_block([&ran](int, Counters&) { ++ran; }, 100, c);
    std::cout << "  threads run " << ran << ", steps (warps) " << c.steps << ", idle_lane_steps " << c.idle_lane_steps
              << ": the last warp has " << c.idle_lane_steps << " lanes past n_threads\n";
    Counters d;
    run_block([](int, Counters&) {}, 256, d);
    std::cout << "  one block of 256 threads: steps (warps) " << d.steps << ", idle_lane_steps " << d.idle_lane_steps << "\n";
    std::cout << "rule: keep the threads per block a multiple of the warp size, and ask the runtime for that size\n";
    bool ok = ran == 100 && c.steps == 13 && c.idle_lane_steps == 4 && d.idle_lane_steps == 0;
    return ok ? 0 : 1;
}
