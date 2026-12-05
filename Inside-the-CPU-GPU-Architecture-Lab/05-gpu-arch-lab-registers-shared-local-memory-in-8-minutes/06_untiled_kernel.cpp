// GPU Registers and Shared Memory in 8 Minutes - slide 6: the demo: an untiled matrix multiply
// Build: make 06_untiled_kernel
//
// C = A x B with N = 8 and one thread per element of C: 64 threads in 4 blocks of 4 x 4 threads.
// Every thread loads a whole row of A and a whole column of B from global memory: 16 trips per
// thread, 1024 in total. The result is checked against a plain CPU loop.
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

int main() {
    fill_inputs();
    Counters c;
    for (int by = 0; by < N / TILE; ++by) {        // the grid: 2 x 2 blocks
        for (int bx = 0; bx < N / TILE; ++bx) {
            // ---- the slide ----
            // the simulator from episode 2: run_block, Counters
            auto untiled = [&](int tid, Counters& cnt) {
                int row = by * TILE + tid / TILE;  // block (by, bx), thread tid
                int col = bx * TILE + tid % TILE;
                float sum = 0.0f;                  // lives in a register
                for (int k = 0; k < N; ++k)        // 2 * N = 16 global loads
                    sum += load(A, row * N + k, cnt) * load(B, k * N + col, cnt);
                C[row * N + col] = sum;            // one global store
            };
            run_block(untiled, TILE * TILE, c);    // 16 threads: 2 warps of 8
            // 4 blocks x 16 threads x 16 loads = 1024 trips to global memory
            // ---- end of the slide ----
        }
    }

    int wrong = 0;
    for (int row = 0; row < N; ++row)
        for (int col = 0; col < N; ++col)
            if (C[row * N + col] != reference(row, col)) ++wrong;

    std::cout << "untiled " << N << " x " << N << " multiply: " << N * N << " threads, blocks of " << TILE * TILE
              << "\n";
    std::cout << "warps issued        : " << c.steps << " (2 per block)\n";
    std::cout << "idle lane steps     : " << c.idle_lane_steps << " (16 threads fill 2 warps exactly)\n";
    std::cout << "global loads        : " << c.mem_transactions << "\n";
    std::cout << "global loads/thread : " << c.mem_transactions / (N * N) << "\n";
    std::cout << "C[0][0] = " << C[0] << ", C[7][7] = " << C[N * N - 1] << "\n";
    std::cout << "matches the CPU loop: " << (wrong == 0 ? "yes" : "NO") << "\n";
    return wrong == 0 ? 0 : 1;
}
