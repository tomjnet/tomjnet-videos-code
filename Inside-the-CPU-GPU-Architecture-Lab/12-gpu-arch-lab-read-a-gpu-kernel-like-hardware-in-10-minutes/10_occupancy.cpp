// Read a GPU Kernel Like Hardware in 10 Minutes - slide 10: question 5: occupancy
// Build: make 10_occupancy
//
// Occupancy is resident warps over the most the streaming multiprocessor (SM, a compute unit on AMD
// hardware) could hold. The SM below is a model: its counts are parameters, not vendor facts. The table
// shows which resource limits four kernels: the sum without a tile, with a small and a large tile, and
// a kernel that needs many registers per thread.
#include <algorithm>
#include <initializer_list>
#include <iostream>

constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

// occupancy = resident warps / the most the SM could hold
struct Needs { int regs_per_thread; int shared_bytes_per_block; };
struct Sm { int max_warps; int reg_slots; int shared_bytes; };
int resident_warps(Needs n, Sm sm, int block_threads) {
    int by_regs = sm.reg_slots / (n.regs_per_thread * WARP);
    int blocks = n.shared_bytes_per_block == 0 ? sm.max_warps
               : sm.shared_bytes / n.shared_bytes_per_block;
    int by_shared = blocks * (block_threads / WARP);
    return std::min({sm.max_warps, by_regs, by_shared});
}
// the sum needs few registers: its shared tile is the limit

struct Row { const char* name; Needs needs; };

int main() {
    const Sm sm{64, 8192, 16384};                // model SM: 64 warps, 8192 register slots, 16 KiB shared memory
    const int block_threads = 64;                // 8 warps per block

    const Row rows[] = {
        {"sum, no tile            ", {4, 0}},
        {"sum, 512 B tile         ", {4, 512}},
        {"sum, 4 KiB tile         ", {4, 4096}},
        {"kernel with 40 registers", {40, 0}},
    };

    std::cout << "model SM: " << sm.max_warps << " warps, " << sm.reg_slots << " register slots, "
              << sm.shared_bytes << " bytes of shared memory\n\n";
    std::cout << "kernel                     resident  occupancy  limited by\n";
    int resident[4] = {0, 0, 0, 0};
    int i = 0;
    for (const Row& r : rows) {
        int warps = resident_warps(r.needs, sm, block_threads);
        int by_regs = sm.reg_slots / (r.needs.regs_per_thread * WARP);
        const char* limit = warps == sm.max_warps ? "the SM itself" : (warps == by_regs ? "registers per thread" : "shared memory per block");
        std::cout << "  " << r.name << "   " << warps << "\t      " << 100 * warps / sm.max_warps << "%\t " << limit << "\n";
        resident[i++] = warps;
    }
    std::cout << "\nmore occupancy only helps while it hides stalls: after the tile the sum has few stalls left\n";

    bool ok = resident[0] == 64 && resident[1] == 64 && resident[2] == 32 && resident[3] == 25;
    return ok ? 0 : 1;
}
