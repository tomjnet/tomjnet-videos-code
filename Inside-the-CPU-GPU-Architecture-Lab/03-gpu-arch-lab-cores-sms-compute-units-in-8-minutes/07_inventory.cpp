// GPU Cores, SMs and Compute Units in 8 Minutes - slide 7: print the inventory
// Build: make 07_inventory
//
// The demo of the episode: a generic compute block built from parameters, printed as an inventory.
// Change a default in BlockParams, rebuild, and read the new inventory.
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <vector>

constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

struct ExecutionUnit { bool alu = true; int registers = 16; bool fetch_decode = false; bool branch_predictor = false; };
struct Scheduler    { int resident_warps; };
struct LocalStorage { int registers_per_thread; int shared_memory_kib; };
struct MemoryPath   { int l1_kib; int l2_kib; };
struct ComputeBlock {                            // slide 6
    Scheduler                  scheduler;
    std::vector<ExecutionUnit> units;
    LocalStorage               local;
    MemoryPath                 path;
    int                        tensor_units;
};

// ---- the slide, part 1 ----
struct BlockParams {          // counts are parameters, not vendor facts
    int execution_units = 64;
    int registers_per_thread = 16;
    int shared_memory_kib = 48;
    int resident_warps = 4;
    int tensor_units = 0;
};
// ---- end of part 1 ----

static ComputeBlock make_block(const BlockParams& p) {
    ExecutionUnit unit;
    unit.registers = p.registers_per_thread;
    return ComputeBlock{Scheduler{p.resident_warps},
                        std::vector<ExecutionUnit>(static_cast<std::size_t>(p.execution_units), unit),
                        LocalStorage{p.registers_per_thread, p.shared_memory_kib},
                        MemoryPath{64, 512},     // cache sizes of the model, in KiB
                        p.tensor_units};
}

static void row(const char* part, long long count, const char* job) {
    std::cout << std::left << std::setw(16) << part << std::right << std::setw(3) << count << "  " << job << "\n";
}

static void print_inventory(const ComputeBlock& b) {
    row("scheduler", 1, "picks which warp runs next");
    row("resident warps", b.scheduler.resident_warps, "loaded and ready, the scheduler picks among them");
    row("execution units", static_cast<long long>(b.units.size()), "ALU plus registers, no fetch, no predictor");
    row("registers", b.local.registers_per_thread, "per thread: the locals of a kernel, fastest storage");
    row("shared mem KiB", b.local.shared_memory_kib, "per block, on chip, managed by the programmer");
    row("L1 cache KiB", b.path.l1_kib, "memory path, shared by every thread of the block");
    row("L2 cache KiB", b.path.l2_kib, "memory path, then the controller and VRAM");
    row("tensor units", b.tensor_units, "fixed function matrix multiply, optional");
}

static long long register_storage(const ComputeBlock& b) {   // every resident thread needs its own set
    return static_cast<long long>(b.scheduler.resident_warps) * WARP * b.local.registers_per_thread;
}

int main() {
    // ---- the slide, part 2 ----
    ComputeBlock block = make_block(BlockParams{});
    print_inventory(block);       // one line per part, with its job
    // scheduler         1  picks which warp runs next
    // execution units  64  ALU plus registers, no fetch, no predictor
    // ---- end of part 2 ----

    BlockParams wide;
    wide.registers_per_thread = 32;               // change one parameter
    ComputeBlock block2 = make_block(wide);
    std::cout << "\nwith 32 registers per thread:\n";
    print_inventory(block2);

    long long before = register_storage(block);
    long long after = register_storage(block2);
    std::cout << "\nregister storage = resident warps x " << WARP << " lanes x registers per thread\n";
    std::cout << "  16 registers per thread: " << before << " registers in the block\n";
    std::cout << "  32 registers per thread: " << after << " registers in the block\n";
    std::cout << "registers decide how many warps fit: the occupancy episode comes back to this\n";
    return after == 2 * before ? 0 : 1;
}
