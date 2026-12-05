// GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 6: from the table to occupancy
// Build: make 06_occupancy
//
// resident() turns the resource table into a number of resident blocks and the name of the resource
// that set it. main() prints every ceiling for one kernel, so the minimum can be read by eye, then
// shows how the limit moves when one need changes. Counts are model parameters, not vendor facts.
#include <iostream>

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

// ---- the slide ----
struct Residency { int blocks; const char* limit; };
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
// ---- end of the slide ----

static int percent(int warps, const SmLimits& sm) { return (100 * warps + sm.max_warps / 2) / sm.max_warps; }

static int show(const SmLimits& sm, const KernelNeeds& k) {
    int per_block = k.block_threads / WARP;
    Residency r = resident(sm, k);
    int warps = r.blocks * per_block;
    std::cout << k.name << ": " << k.regs_per_thread << " registers per thread, " << k.shared_kib
              << " KiB per block, blocks of " << k.block_threads << " threads (" << per_block << " warps)\n";
    std::cout << "  ceiling from warp slots    : " << sm.max_warps / per_block << " blocks\n";
    std::cout << "  ceiling from block slots   : " << sm.max_blocks << " blocks\n";
    std::cout << "  ceiling from registers     : " << sm.registers / (k.regs_per_thread * k.block_threads) << " blocks\n";
    if (k.shared_kib > 0)
        std::cout << "  ceiling from shared memory : " << sm.shared_kib / k.shared_kib << " blocks\n";
    else
        std::cout << "  ceiling from shared memory : none, the kernel uses no shared memory\n";
    std::cout << "  resident: " << r.blocks << " blocks = " << warps << " of " << sm.max_warps << " warps, occupancy "
              << percent(warps, sm) << "%, limit: " << r.limit << "\n";
    return percent(warps, sm);
}

int main() {
    SmLimits sm;
    int base = show(sm, {"particle step", 16, 2, 128});
    std::cout << "\nthe same kernel after the compiler keeps fewer values live:\n";
    int fewer = show(sm, {"particle step, 8 registers", 8, 2, 128});
    std::cout << "\nthe same kernel with a big tile in shared memory:\n";
    int tiled = show(sm, {"particle step, 16 KiB tile", 8, 16, 128});

    std::cout << "\nhalf a block does not fit: every division above is an integer division on purpose\n";
    bool ok = base == 50 && fewer == 100 && tiled == 33;
    return ok ? 0 : 1;
}
