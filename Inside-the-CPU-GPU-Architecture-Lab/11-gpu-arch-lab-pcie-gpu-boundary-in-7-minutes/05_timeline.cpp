// PCIe and the GPU Boundary in 7 Minutes - slide 5: upload, kernel, download
// Build: make 05_timeline
//
// The end to end timeline of one job on a discrete GPU: two uploads, the kernel, one download. The kernel
// really runs in the simulator from episode 2 (the counters come from it); the times come from the link
// model of slide 4 and from two device parameters. Typical orders of magnitude, not measurements.
#include <cstddef>
#include <cstdint>
#include <cstdio>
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

int main() {
    const int n = 4194304;                                   // floats per array: 16 MiB
    const double bytes = static_cast<double>(n) * sizeof(float);
    const float a = 0.5f;
    std::vector<float> x(static_cast<std::size_t>(n), 1.0f); // heap, not the stack
    std::vector<float> y(static_cast<std::size_t>(n), 2.0f);
    Link pcie;

    // ---- the slide ----
    // saxpy for the simulator from episode 2: one multiply, one add
    auto saxpy = [&](int tid, Counters&) { y[tid] = a * x[tid] + y[tid]; };

    Stages s;                                      // all in milliseconds
    s.upload_ms = 2 * copy_ms(pcie, bytes, true);  // x and y: 2 crossings
    Counters c;
    run_block(saxpy, n, c);                        // c.steps: warps issued
    s.kernel_ms = LAUNCH_US / 1e3 + double(c.steps) * STEP_NS / 1e6;
    s.download_ms = copy_ms(pcie, bytes, true);    // only y: 1 crossing
    // ---- end of the slide ----

    double total = s.upload_ms + s.kernel_ms + s.download_ms;
    std::printf("saxpy on %d floats per array (%.0f MiB), pinned memory, typical link, not measured\n\n", n,
                bytes / 1048576.0);
    std::printf("  c.steps = %llu warps issued, c.idle_lane_steps = %llu\n\n",
                static_cast<unsigned long long>(c.steps), static_cast<unsigned long long>(c.idle_lane_steps));
    std::printf("  %-12s %9s %7s\n", "stage", "ms", "share");
    std::printf("  %-12s %9.3f %6.0f%%\n", "upload x, y", s.upload_ms, 100 * s.upload_ms / total);
    std::printf("  %-12s %9.3f %6.0f%%\n", "kernel", s.kernel_ms, 100 * s.kernel_ms / total);
    std::printf("  %-12s %9.3f %6.0f%%\n", "download y", s.download_ms, 100 * s.download_ms / total);
    std::printf("  %-12s %9.3f\n\n", "total", total);

    // the picture of the slide, 60 columns wide: U upload, K kernel, D download
    const int width = 60;
    int u_cols = static_cast<int>(width * s.upload_ms / total + 0.5);
    int k_cols = static_cast<int>(width * s.kernel_ms / total + 0.5);
    if (k_cols < 1) k_cols = 1;
    std::printf("  PCIe |");
    for (int i = 0; i < width; ++i) std::printf("%c", i < u_cols ? 'U' : (i < u_cols + k_cols ? '.' : 'D'));
    std::printf("|\n  SMs  |");
    for (int i = 0; i < width; ++i) std::printf("%c", (i >= u_cols && i < u_cols + k_cols) ? 'K' : '.');
    std::printf("|\n\n");
    std::printf("the transfers are %.0f%% of the total: the GPU waits, works briefly, waits again\n",
                100 * (s.upload_ms + s.download_ms) / total);

    // correctness: the kernel really ran on every thread
    const float expected = 2.0f + a * 1.0f;
    if (y[0] != expected || y[static_cast<std::size_t>(n) - 1] != expected) {
        std::printf("FAIL: saxpy result is wrong\n");
        return 1;
    }
    return 0;
}
