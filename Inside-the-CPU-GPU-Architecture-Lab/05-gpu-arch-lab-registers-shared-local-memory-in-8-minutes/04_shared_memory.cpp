// GPU Registers and Shared Memory in 8 Minutes - slide 4: shared memory: small, on chip, yours
// Build: make 04_shared_memory
//
// The memory model of this episode: load() is global memory and counts one transaction per call,
// Shared is the on chip memory of one block and counts nothing. Copy 32 values in once, read them
// many times, and compare the transactions with reading global memory every time.
#include <cstdint>
#include <iostream>

// ---- the simulator, identical in every episode (only the parts this file uses) ----
constexpr int WARP = 8;                          // lanes per warp in the model (32 on NVIDIA, for example)

struct Counters {                                // what the hardware would pay; kernels and helpers bump them
    std::uint64_t steps = 0;                     // instructions issued to the warp (one per lockstep step)
    std::uint64_t idle_lane_steps = 0;           // lane was masked off while the warp ran a step
    std::uint64_t mem_transactions = 0;          // trips to global memory
    std::uint64_t stalls = 0;                    // steps a warp waited on memory
};
// ---- end of the simulator ----

// ---- the slide ----
// global memory: every access is a trip off the compute block
float load(const float* mem, int addr, Counters& c) {
    ++c.mem_transactions;              // the counter the demo reads
    return mem[addr];
}
constexpr int TILE = 4;                // blocks of 4 x 4 threads
struct Shared {                        // one per block, on chip
    float a[TILE][TILE];               // a tile of A: 16 floats
    float b[TILE][TILE];               // a tile of B: 16 floats
};                                     // 128 bytes, reads count nothing
// ---- end of the slide ----

int main() {
    static float global_a[TILE * TILE];
    static float global_b[TILE * TILE];
    for (int i = 0; i < TILE * TILE; ++i) {
        global_a[i] = static_cast<float>(i + 1);
        global_b[i] = static_cast<float>(2 * i + 1);
    }
    constexpr int READS = 4;           // every value is needed four times, as in the tiled multiply

    Counters every_time;               // no shared memory: go to global memory for every read
    float sum_global = 0.0f;
    for (int r = 0; r < READS; ++r)
        for (int i = 0; i < TILE * TILE; ++i)
            sum_global += load(global_a, i, every_time) * load(global_b, i, every_time);

    Counters once;                     // shared memory: one trip per value, then reuse on chip
    Shared sh{};
    for (int y = 0; y < TILE; ++y)
        for (int x = 0; x < TILE; ++x) {
            sh.a[y][x] = load(global_a, y * TILE + x, once);
            sh.b[y][x] = load(global_b, y * TILE + x, once);
        }
    float sum_shared = 0.0f;
    for (int r = 0; r < READS; ++r)
        for (int y = 0; y < TILE; ++y)
            for (int x = 0; x < TILE; ++x) sum_shared += sh.a[y][x] * sh.b[y][x];

    bool same = sum_global == sum_shared;      // small integers: exact in a float
    std::cout << "sizeof(Shared) = " << sizeof(Shared) << " bytes (two tiles of " << TILE << " x " << TILE
              << " floats)\n";
    std::cout << "global memory every time: " << every_time.mem_transactions << " transactions\n";
    std::cout << "copy once, then reuse   : " << once.mem_transactions << " transactions\n";
    std::cout << "same result             : " << (same ? "yes" : "NO") << " (" << sum_shared << ")\n";
    std::cout << "each value was used " << READS << " times, so shared memory made " << READS
              << " times fewer trips.\n";
    return same ? 0 : 1;
}
