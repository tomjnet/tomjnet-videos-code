// PCIe and the GPU Boundary in 7 Minutes - slide 6: three sizes: who dominates
// Build: make 06_three_sizes
//
// The same saxpy timeline for 4 KiB, 1 MiB and 16 MiB per array. Small jobs are all setup, large jobs are
// all bandwidth, and the kernel never dominates because it does one operation per element it moved.
// Typical orders of magnitude, not measurements: change the Link parameters and read your own table.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <vector>

// ---- the simulator from episode 2 (only the parts this file uses) ----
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

// ---- the link model of slide 4 ----
struct Link {                       // typical values, not measurements
    double setup_us = 20.0;         // driver call plus DMA setup
    double gb_per_s = 32.0;         // PCIe 4.0 x16: 16 lanes, 2 each
    double staging_gb_per_s = 10.0; // pageable only: CPU copy to pinned
};

static double copy_ms(const Link& l, double bytes, bool pinned) {
    double ms = l.setup_us / 1e3 + bytes / (l.gb_per_s * 1e9) * 1e3;
    if (!pinned) ms += bytes / (l.staging_gb_per_s * 1e9) * 1e3;
    return ms;                      // one PCIe crossing, either way
}

// ---- the device, as two parameters ----
constexpr double LAUNCH_US = 5.0;   // a kernel launch: a few microseconds
constexpr double STEP_NS = 0.25;    // one warp step of saxpy: 8 floats, 96 bytes of traffic at about 400 GB/s

struct Stages { double upload_ms = 0; double kernel_ms = 0; double download_ms = 0; };

// the body of slide 5 as a function: upload x and y once, run `passes` kernels in VRAM, download y once
static Stages timeline(const Link& pcie, int n, int passes, bool pinned) {
    const double bytes = static_cast<double>(n) * sizeof(float);
    const float a = 0.5f;
    std::vector<float> x(static_cast<std::size_t>(n), 1.0f);
    std::vector<float> y(static_cast<std::size_t>(n), 2.0f);
    auto saxpy = [&](int tid, Counters&) { y[tid] = a * x[tid] + y[tid]; };

    Stages s;
    s.upload_ms = 2 * copy_ms(pcie, bytes, pinned);          // x and y: 2 crossings
    Counters c;
    for (int pass = 0; pass < passes; ++pass) run_block(saxpy, n, c);
    s.kernel_ms = passes * LAUNCH_US / 1e3 + double(c.steps) * STEP_NS / 1e6;   // one launch per pass
    s.download_ms = copy_ms(pcie, bytes, pinned);            // only y: 1 crossing

    const float expected = 2.0f + static_cast<float>(passes) * a;   // exact in float: halves only
    if (y[0] != expected || y[static_cast<std::size_t>(n) - 1] != expected) {
        std::printf("FAIL: saxpy result is wrong\n");
        std::exit(1);
    }
    return s;
}

int main() {
    Link pcie;
    std::printf("saxpy, 1 pass, pinned memory: total time, transfer share, setup share (model, not measured)\n\n");

    // ---- the slide ----
    // same kernel, three sizes per array: 4 KiB, 1 MiB, 16 MiB
    for (int n : {1024, 262144, 4194304}) {
        Stages s = timeline(pcie, n, 1, true);     // 1 pass, pinned memory
        double total = s.upload_ms + s.kernel_ms + s.download_ms;
        double transfer = (s.upload_ms + s.download_ms) / total;
        double setup = 3 * pcie.setup_us / 1e3 / total;   // 3 crossings
        std::printf("%8d floats %7.3f ms transfer %3.0f%%  setup %3.0f%%\n",
                    n, total, 100 * transfer, 100 * setup);
    }
    // small: setup dominates. large: bandwidth dominates. Never the kernel
    // ---- end of the slide ----

    // the CPU side of the smallest job: 1024 elements at a typical 1 ns per element is about 1 us
    Stages tiny = timeline(pcie, 1024, 1, true);
    double tiny_total_us = (tiny.upload_ms + tiny.kernel_ms + tiny.download_ms) * 1e3;
    std::printf("\n4 KiB: %.1f us through the GPU against about 1 us on the CPU: offloading tiny work is a loss\n",
                tiny_total_us);
    std::printf("bigger batches amortize the setup, they do not fix a kernel that does little work per byte\n");
    return 0;
}
