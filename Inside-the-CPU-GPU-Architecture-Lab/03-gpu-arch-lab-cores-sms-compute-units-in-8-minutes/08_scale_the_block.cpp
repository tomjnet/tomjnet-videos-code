// GPU Cores, SMs and Compute Units in 8 Minutes - slide 8: a gpu is the block, copied
// Build: make 08_scale_the_block
//
// A GPU as a vector of identical compute blocks. The "core count" is blocks times execution units;
// the units per scheduler do not change with the size of the GPU. Counts are model parameters.
#include <cstddef>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <vector>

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
struct BlockParams {                             // slide 7
    int execution_units = 64;
    int registers_per_thread = 16;
    int shared_memory_kib = 48;
    int resident_warps = 4;
    int tensor_units = 0;
};

static ComputeBlock make_block(const BlockParams& p) {
    return ComputeBlock{Scheduler{p.resident_warps},
                        std::vector<ExecutionUnit>(static_cast<std::size_t>(p.execution_units)),
                        LocalStorage{p.registers_per_thread, p.shared_memory_kib},
                        MemoryPath{64, 512},
                        p.tensor_units};
}

struct Gpu { std::vector<ComputeBlock> blocks; };   // the slide's first line

static Gpu make_gpu(int n_blocks, const BlockParams& p) {
    return Gpu{std::vector<ComputeBlock>(static_cast<std::size_t>(n_blocks), make_block(p))};
}

static long long core_count(const Gpu& g) {
    long long n = 0;
    for (const ComputeBlock& b : g.blocks) n += static_cast<long long>(b.units.size());
    return n;
}

static long long units_per_scheduler(const Gpu& g) {   // one scheduler per compute block
    return core_count(g) / static_cast<long long>(g.blocks.size());
}

int main() {
    // ---- the slide ----
    // struct Gpu { std::vector<ComputeBlock> blocks; };   (declared above, the helpers need it)
    Gpu small = make_gpu(8,  BlockParams{});          // 8 blocks x 64 units
    Gpu large = make_gpu(64, BlockParams{});          // same block, 8x more
    // the marketing "core count" is blocks times execution units
    std::cout << core_count(small) << "\n";           // 512
    std::cout << core_count(large) << "\n";           // 4096
    // schedulers grow with blocks, not with units: control stays small
    std::cout << units_per_scheduler(large) << "\n";  // 64
    // ---- end of the slide ----

    std::cout << "\n            control paths  execution units  units per control path\n";
    for (const Gpu* g : {&small, &large}) {
        std::cout << (g == &small ? "small GPU   " : "large GPU   ") << std::setw(13) << g->blocks.size()
                  << std::setw(17) << core_count(*g) << std::setw(24) << units_per_scheduler(*g) << "\n";
    }
    std::cout << "8 core CPU  " << std::setw(13) << 8 << std::setw(17) << 8 << std::setw(24) << 1
              << "   (every core owns its control)\n";
    std::cout << "a larger GPU runs more warps at once; one thread is not faster, the execution unit is the same\n";

    bool ok = core_count(small) == 512 && core_count(large) == 4096
              && units_per_scheduler(small) == units_per_scheduler(large);
    return ok ? 0 : 1;
}
