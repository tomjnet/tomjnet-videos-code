// GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 5: the resource table in c++
// Build: make 05_resource_table
//
// The two structs of the model: what one SM (or CU) has, and what one kernel asks for at launch.
// Every count is a parameter chosen so the arithmetic is easy to follow, not a vendor fact:
// change the defaults to the table of the part you have.
#include <iostream>

constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

// ---- the slide ----
struct SmLimits {           // one SM or CU: parameters, not facts
    int max_warps  = 96;    // warp slots: 768 threads, 8 lanes each
    int max_blocks = 8;     // block slots of the scheduler
    int registers  = 7680;  // register file entries of the whole SM
    int shared_kib = 32;    // on chip shared memory, all blocks
};
struct KernelNeeds {        // what one kernel asks for at launch
    const char* name;
    int regs_per_thread;    // live locals of one thread
    int shared_kib;         // shared memory per block, 0 if unused
    int block_threads;      // threads per block, a multiple of WARP
};
// ---- end of the slide ----

int main() {
    SmLimits sm;
    KernelNeeds k{"particle step", 16, 2, 128};

    int max_threads = sm.max_warps * WARP;
    std::cout << "one SM (or CU) of the model\n";
    std::cout << "  warp slots              : " << sm.max_warps << " (" << max_threads << " threads at " << WARP << " lanes per warp)\n";
    std::cout << "  block slots             : " << sm.max_blocks << "\n";
    std::cout << "  register file entries   : " << sm.registers << " (" << sm.registers / max_threads
              << " per thread if every warp slot is full)\n";
    std::cout << "  shared memory           : " << sm.shared_kib << " KiB for all resident blocks\n";

    std::cout << "one kernel at launch: " << k.name << "\n";
    std::cout << "  registers per thread    : " << k.regs_per_thread << "\n";
    std::cout << "  shared memory per block : " << k.shared_kib << " KiB\n";
    std::cout << "  threads per block       : " << k.block_threads << " (" << k.block_threads / WARP << " warps)\n";

    std::cout << "one resident block of this kernel holds\n";
    std::cout << "  " << k.regs_per_thread * k.block_threads << " of " << sm.registers << " registers, "
              << k.shared_kib << " of " << sm.shared_kib << " KiB, "
              << k.block_threads / WARP << " of " << sm.max_warps << " warp slots, 1 of " << sm.max_blocks << " block slots\n";

    bool ok = max_threads == 768 && k.block_threads % WARP == 0;
    return ok ? 0 : 1;
}
