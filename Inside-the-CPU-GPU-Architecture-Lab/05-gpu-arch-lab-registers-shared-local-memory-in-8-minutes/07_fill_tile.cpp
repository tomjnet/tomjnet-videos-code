// GPU Registers and Shared Memory in 8 Minutes - slide 7: tiling: load a tile once
// Build: make 07_fill_tile
//
// The fill phase of one tile step, for one block: the 16 threads work as a team, each one loads one
// element of A and one of B into the shared memory of the block. 32 trips, and then both tiles sit
// on the chip. The program prints the tiles and checks them against the matrices.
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

// global memory: every access is a trip off the compute block
float load(const float* mem, int addr, Counters& c) {
    ++c.mem_transactions;              // the counter the demo reads
    return mem[addr];
}

constexpr int N = 8;                   // C = A x B, N x N, one thread per element of C
constexpr int TILE = 4;                // blocks of 4 x 4 threads
static float A[N * N];                 // global memory (VRAM in the model)
static float B[N * N];

static void fill_inputs() {            // small integers: every product and sum is exact in a float
    for (int i = 0; i < N * N; ++i) {
        A[i] = static_cast<float>(i % 7 + 1);
        B[i] = static_cast<float>(i % 5 + 1);
    }
}

struct Shared {                        // one per block, on chip: reads and writes count nothing
    float a[TILE][TILE];               // a tile of A: 16 floats
    float b[TILE][TILE];               // a tile of B: 16 floats
};

int main() {
    fill_inputs();
    Counters c;
    Shared sh{};
    int by = 0, bx = 1;                        // the block in the top right corner of C
    int t = 1;                                 // second tile step: columns 4 to 7 of A, rows 4 to 7 of B

    // ---- the slide ----
    // tile step t, block (by, bx): each thread fetches two elements
    auto fill = [&](int tid, Counters& cnt) {
        int ty = tid / TILE, tx = tid % TILE;
        int row = by * TILE + ty, col = bx * TILE + tx;
        sh.a[ty][tx] = load(A, row * N + (t * TILE + tx), cnt);
        sh.b[ty][tx] = load(B, (t * TILE + ty) * N + col, cnt);
    };
    run_block(fill, TILE * TILE, c);       // 32 global loads, once
    // ---- end of the slide ----

    int wrong = 0;
    std::cout << "block (" << by << ", " << bx << "), tile step " << t << "\n\nsh.a        sh.b\n";
    for (int y = 0; y < TILE; ++y) {
        for (int x = 0; x < TILE; ++x) {
            std::cout << sh.a[y][x] << " ";
            if (sh.a[y][x] != A[(by * TILE + y) * N + (t * TILE + x)]) ++wrong;
        }
        std::cout << "    ";
        for (int x = 0; x < TILE; ++x) {
            std::cout << sh.b[y][x] << " ";
            if (sh.b[y][x] != B[(t * TILE + y) * N + (bx * TILE + x)]) ++wrong;
        }
        std::cout << "\n";
    }
    std::cout << "\nglobal loads: " << c.mem_transactions << " (16 threads x 2), warps issued: " << c.steps << "\n";
    std::cout << "tiles match the matrices: " << (wrong == 0 ? "yes" : "NO") << "\n";
    return wrong == 0 ? 0 : 1;
}
