// GPU Cores, SMs and Compute Units in 8 Minutes - slide 6: the compute block as nested structs
// Build: make 06_compute_block
//
// The generic compute block (streaming multiprocessor on NVIDIA, compute unit on AMD) as a type.
// The program builds one block by hand and walks its four parts. Counts are parameters, not vendor facts.
#include <cstddef>
#include <iostream>
#include <vector>

struct ExecutionUnit {             // slide 5: what a GPU "core" count counts
    bool alu = true;
    int  registers = 16;
    bool fetch_decode = false;
    bool branch_predictor = false;
};

// ---- the slide ----
struct Scheduler    { int resident_warps; };    // picks a ready warp
struct LocalStorage { int registers_per_thread; // per thread, fastest
                      int shared_memory_kib; }; // per block, by hand
struct MemoryPath   { int l1_kib; int l2_kib; };// the way to VRAM
struct ComputeBlock {                           // SM (NVIDIA), CU (AMD)
    Scheduler                  scheduler;       // one, not one per unit
    std::vector<ExecutionUnit> units;           // the "cores"
    LocalStorage               local;           // registers, shared mem
    MemoryPath                 path;            // caches, controller
    int                        tensor_units;    // matrix units, if any
};
// ---- end of the slide ----

int main() {
    ComputeBlock block{Scheduler{4}, std::vector<ExecutionUnit>(64), LocalStorage{16, 48}, MemoryPath{64, 512}, 0};

    std::size_t with_own_control = 0;
    for (const ExecutionUnit& u : block.units)
        if (u.fetch_decode || u.branch_predictor) ++with_own_control;

    std::cout << "compute block (SM on NVIDIA, CU on AMD), counts are model parameters\n";
    std::cout << "  scheduler      : 1, holds " << block.scheduler.resident_warps << " resident warps\n";
    std::cout << "  execution units: " << block.units.size() << ", with their own control logic: " << with_own_control << "\n";
    std::cout << "  local storage  : " << block.local.registers_per_thread << " registers per thread, "
              << block.local.shared_memory_kib << " KiB shared memory per block\n";
    std::cout << "  memory path    : L1 " << block.path.l1_kib << " KiB, L2 " << block.path.l2_kib << " KiB, then VRAM\n";
    std::cout << "  tensor units   : " << block.tensor_units << "\n";
    std::cout << "one scheduler in front of " << block.units.size() << " units: control is paid once per block\n";
    return with_own_control == 0 ? 0 : 1;
}
