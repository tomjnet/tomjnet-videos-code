// GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 7: three kernels, three limits
// Build: make 07_three_kernels
//
// The practical demo of the episode: occupancy of three kernels on the same SM, with the limiting
// resource of each, then the fix that each limit suggests. Counts are model parameters, not vendor
// facts: change SmLimits and the needs, rebuild, and watch the limit move.
#include <iomanip>
#include <iostream>
#include <string>

constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

struct SmLimits {           // slide 5
    int max_warps  = 96;    // warp slots: 768 threads, 8 lanes each
    int max_blocks = 8;     // block slots of the scheduler
    int registers  = 7680;  // register file entries of the whole SM
    int shared_kib = 32;    // on chip shared memory, all blocks
};
struct KernelNeeds {        // slide 5
    const char* name;
    int regs_per_thread;    // live locals of one thread
    int shared_kib;         // shared memory per block, 0 if unused
    int block_threads;      // threads per block, a multiple of WARP
};

struct Residency { int blocks; const char* limit; };            // slide 6
Residency resident(const SmLimits& sm, const KernelNeeds& k) {
    int per_block = k.block_threads / WARP;       // warps per block
    Residency r{sm.max_warps / per_block, "warp slots"};
    auto cap = [&](int have, int need, const char* why) {
        if (need > 0 && have / need < r.blocks) r = {have / need, why};
    };                                            // keep the minimum
    cap(sm.max_blocks, 1, "block size");          // many small blocks
    cap(sm.registers, k.regs_per_thread * k.block_threads, "registers");
    cap(sm.shared_kib, k.shared_kib, "shared memory");
    return r;           // occupancy: r.blocks * per_block / max_warps
}

static int g_last_percent = 0;                   // so main() can check what the row printed

static void print_row(const KernelNeeds& k, const Residency& r, const SmLimits& sm) {
    int warps = r.blocks * (k.block_threads / WARP);
    g_last_percent = (100 * warps + sm.max_warps / 2) / sm.max_warps;
    std::string limit = r.limit;
    if (warps == sm.max_warps) limit = "none, every warp slot is full";
    std::cout << "  " << std::left << std::setw(29) << k.name << std::right
              << std::setw(3) << k.regs_per_thread << " regs "
              << std::setw(3) << k.shared_kib << " KiB "
              << std::setw(4) << k.block_threads << " threads/block  ->  "
              << std::setw(2) << r.blocks << " blocks, "
              << std::setw(2) << warps << " of " << sm.max_warps << " warps, "
              << std::setw(3) << g_last_percent << "%   limit: " << limit << "\n";
}

int main() {
    int seen[3] = {0, 0, 0};
    int row = 0;

    std::cout << "three kernels on the same SM\n";
    // ---- the slide ----
    SmLimits sm;
    KernelNeeds kernels[] = {
        {"saxpy",          4,  0,  64},  // tiny kernel, small blocks
        {"tiled stencil",  8, 12, 128},  // one 12 KiB tile per block
        {"particle step", 16,  2, 128},  // many live locals per thread
    };
    for (const KernelNeeds& k : kernels)
        print_row(k, resident(sm, k), sm);  // warps, occupancy, limit
    // ---- end of the slide ----

    for (const KernelNeeds& k : kernels) {           // the same numbers again, kept for the check
        Residency r = resident(sm, k);
        seen[row++] = (100 * r.blocks * (k.block_threads / WARP) + sm.max_warps / 2) / sm.max_warps;
    }

    std::cout << "\nthe fix that each limit suggests\n";
    KernelNeeds fixes[] = {
        {"saxpy, blocks of 128",          4, 0, 128},  // block size: launch bigger blocks
        {"tiled stencil, 4 KiB tile",     8, 4, 128},  // shared memory: a smaller tile, less reuse
        {"particle step, 10 registers",  10, 2, 128},  // registers: fewer live locals per thread
    };
    for (const KernelNeeds& k : fixes)
        print_row(k, resident(sm, k), sm);

    std::cout << "\nhigher is not automatically faster: slide 8 computes how much occupancy is enough\n";
    bool ok = seen[0] == 67 && seen[1] == 33 && seen[2] == 50 && g_last_percent == 100;
    return ok ? 0 : 1;
}
