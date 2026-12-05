// GPU Registers and Shared Memory in 8 Minutes - slide 8: reuse: many reads, zero trips
// Build: make 08_reuse_tile
//
// The whole tiled multiply: per block, two tile steps of fill (2 global loads per thread) and reuse
// (4 products per thread from shared memory, no trip). The end of run_block is the barrier between
// the phases. It prints the global loads next to the untiled kernel of slide 6 and checks that both
// produce the same matrix.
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
static float C[N * N];

static void fill_inputs() {            // small integers: every product and sum is exact in a float
    for (int i = 0; i < N * N; ++i) {
        A[i] = static_cast<float>(i % 7 + 1);
        B[i] = static_cast<float>(i % 5 + 1);
    }
}

static float reference(int row, int col) {   // plain CPU loop, no counters: the expected value
    float sum = 0.0f;
    for (int k = 0; k < N; ++k) sum += A[row * N + k] * B[k * N + col];
    return sum;
}

struct Shared {                        // one per block, on chip: reads and writes count nothing
    float a[TILE][TILE];               // a tile of A: 16 floats
    float b[TILE][TILE];               // a tile of B: 16 floats
};

static std::uint64_t untiled_loads(float* out) {   // slide 6 again, for the comparison
    Counters c;
    for (int by = 0; by < N / TILE; ++by)
        for (int bx = 0; bx < N / TILE; ++bx) {
            auto untiled = [&](int tid, Counters& cnt) {
                int row = by * TILE + tid / TILE;
                int col = bx * TILE + tid % TILE;
                float sum = 0.0f;
                for (int k = 0; k < N; ++k) sum += load(A, row * N + k, cnt) * load(B, k * N + col, cnt);
                out[row * N + col] = sum;
            };
            run_block(untiled, TILE * TILE, c);
        }
    return c.mem_transactions;
}

int main() {
    fill_inputs();
    Counters c;
    for (int by = 0; by < N / TILE; ++by) {
        for (int bx = 0; bx < N / TILE; ++bx) {
            Shared sh{};                       // every block starts with its own, empty shared memory
            float sum[TILE * TILE] = {};       // on a GPU each running sum is a register of its thread;
            int t = 0;                         // the model keeps them here because the kernel has two phases
            auto fill = [&](int tid, Counters& cnt) {            // slide 7
                int ty = tid / TILE, tx = tid % TILE;
                int row = by * TILE + ty, col = bx * TILE + tx;
                sh.a[ty][tx] = load(A, row * N + (t * TILE + tx), cnt);
                sh.b[ty][tx] = load(B, (t * TILE + ty) * N + col, cnt);
            };

            // ---- the slide ----
            auto reuse = [&](int tid, Counters&) { // no global trip in here
                int ty = tid / TILE, tx = tid % TILE;
                for (int k = 0; k < TILE; ++k)     // 4 products from the tile
                    sum[tid] += sh.a[ty][k] * sh.b[k][tx];
            };
            for (t = 0; t < N / TILE; ++t) {       // 2 tile steps per block
                run_block(fill, TILE * TILE, c);   // 2 global loads per thread
                run_block(reuse, TILE * TILE, c);  // barrier between the phases
            }
            // per thread: 2 * N / TILE = 4 global loads instead of 16
            // ---- end of the slide ----

            for (int tid = 0; tid < TILE * TILE; ++tid)          // one global store per thread
                C[(by * TILE + tid / TILE) * N + (bx * TILE + tid % TILE)] = sum[tid];
        }
    }

    static float untiled_c[N * N];
    std::uint64_t before = untiled_loads(untiled_c);
    int wrong = 0;
    for (int i = 0; i < N * N; ++i)
        if (C[i] != untiled_c[i] || C[i] != reference(i / N, i % N)) ++wrong;

    std::cout << "global loads, untiled: " << before << " (" << before / (N * N) << " per thread)\n";
    std::cout << "global loads, tiled  : " << c.mem_transactions << " (" << c.mem_transactions / (N * N)
              << " per thread)\n";
    std::cout << "ratio                : " << before / c.mem_transactions << " times fewer trips (the tile size)\n";
    std::cout << "warps issued, tiled  : " << c.steps << " (4 blocks x 2 tile steps x 2 phases x 2 warps)\n";
    std::cout << "same matrix          : " << (wrong == 0 ? "yes" : "NO") << "\n";
    return wrong == 0 ? 0 : 1;
}
