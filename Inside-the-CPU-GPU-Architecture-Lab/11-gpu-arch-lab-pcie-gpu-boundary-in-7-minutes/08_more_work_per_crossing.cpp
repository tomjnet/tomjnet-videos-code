// PCIe and the GPU Boundary in 7 Minutes - slide 8: cross less, and what comes next
// Build: make 08_more_work_per_crossing
//
// Keep the data in VRAM: upload once, run 1, 10 or 100 passes of the kernel on the device, download once.
// The transfer share falls as the work per byte rises (arithmetic intensity, the topic of the next
// episode). The last experiment pays the staging copy of pageable memory. Model, not measurements.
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
    std::printf("saxpy on 1 MiB per array, uploaded once, downloaded once (model, not measured)\n\n");

    // ---- the slide ----
    // keep the data in VRAM: more work per PCIe crossing
    for (int passes : {1, 10, 100}) {
        Stages s = timeline(pcie, 262144, passes, true);  // upload once
        double total = s.upload_ms + s.kernel_ms + s.download_ms;
        double transfer = (total - s.kernel_ms) / total;
        std::printf("%3d passes  kernel %6.3f ms  transfer %3.0f%%\n",
                    passes, s.kernel_ms, 100 * transfer);
    }
    // pageable memory pays a staging copy on every crossing
    Stages slow = timeline(pcie, 262144, 1, false);
    // ---- end of the slide ----

    Stages fast = timeline(pcie, 262144, 1, true);
    double slow_total = slow.upload_ms + slow.kernel_ms + slow.download_ms;
    double fast_total = fast.upload_ms + fast.kernel_ms + fast.download_ms;
    std::printf("\n1 pass, pinned   %6.3f ms\n1 pass, pageable %6.3f ms   %.2fx slower: three staging copies\n",
                fast_total, slow_total, slow_total / fast_total);
    std::printf("\nthe checklist: batch small transfers, pin the buffers, overlap copies with compute,\n");
    std::printf("and above all raise the work per byte\n");
    return 0;
}
