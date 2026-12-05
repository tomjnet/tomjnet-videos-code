// GPU Registers and Shared Memory in 8 Minutes - slide 9: tile size: trips against bytes
// Build: make 09_tile_size
//
// The tiled multiply of slide 8 with the tile size as a run time parameter (a block is tile x tile
// threads). report() runs it in the simulator, compares the measured global loads with the formula
// on the slide, and checks the matrix. Trips fall with the tile, shared memory grows with its square.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iostream>
#include <vector>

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

static int failures = 0;

static std::size_t at(int i) { return static_cast<std::size_t>(i); }

static void report(int tile, int loads, int bytes) {   // runs the simulator, compares
    Counters c;
    for (int by = 0; by < N / tile; ++by) {
        for (int bx = 0; bx < N / tile; ++bx) {
            std::vector<float> sha(at(tile * tile)), shb(at(tile * tile));   // shared memory of the block
            std::vector<float> sum(at(tile * tile), 0.0f);                   // one register per thread
            int t = 0;
            auto fill = [&](int tid, Counters& cnt) {
                int ty = tid / tile, tx = tid % tile;
                int row = by * tile + ty, col = bx * tile + tx;
                sha[at(tid)] = load(A, row * N + (t * tile + tx), cnt);
                shb[at(tid)] = load(B, (t * tile + ty) * N + col, cnt);
            };
            auto reuse = [&](int tid, Counters&) {
                int ty = tid / tile, tx = tid % tile;
                for (int k = 0; k < tile; ++k) sum[at(tid)] += sha[at(ty * tile + k)] * shb[at(k * tile + tx)];
            };
            for (t = 0; t < N / tile; ++t) {
                run_block(fill, tile * tile, c);
                run_block(reuse, tile * tile, c);
            }
            for (int tid = 0; tid < tile * tile; ++tid)
                C[(by * tile + tid / tile) * N + (bx * tile + tid % tile)] = sum[at(tid)];
        }
    }
    int wrong = 0;
    for (int i = 0; i < N * N; ++i)
        if (C[i] != reference(i / N, i % N)) ++wrong;
    bool ok = wrong == 0 && c.mem_transactions == static_cast<std::uint64_t>(loads)
              && 2 * at(tile * tile) * sizeof(float) == at(bytes);
    if (!ok) ++failures;
    std::cout << "  " << tile << "\t" << loads << "\t\t" << c.mem_transactions << "\t\t" << bytes << "\t\t"
              << c.idle_lane_steps << "\t\t" << (ok ? "ok" : "MISMATCH") << "\n";
}

int main() {
    fill_inputs();
    std::cout << "tile\tformula loads\tmeasured loads\tshared bytes\tidle lane steps\tcheck\n";
    // ---- the slide ----
    for (int tile : {1, 2, 4, 8}) {        // N = 8, 64 threads
        int loads = 2 * N * N * N / tile;  // 1024, 512, 256, 128
        int bytes = 2 * tile * tile * 4;   // 8, 32, 128, 512 per block
        report(tile, loads, bytes);        // runs the simulator, compares
    }
    // trips fall with the tile, shared memory grows with its square
    // ---- end of the slide ----

    std::cout << "\ntile 1 is the untiled kernel; tile 8 loads every element exactly once.\n"
              << "blocks smaller than a warp (tile 1 and 2) leave padded lanes idle: see the counter.\n"
              << "the price is shared memory per block, which limits how many blocks are resident (episode 8).\n";
    return failures == 0 ? 0 : 1;
}
