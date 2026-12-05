// PCIe and the GPU Boundary in 7 Minutes - slide 7: overlap copies with compute
// Build: make 07_overlap
//
// One clock per engine: the upload copy engine, the SMs and the download copy engine. A chunk's stage starts
// when its engine is free and its input has arrived, so three chunks can be in flight at once. No copy gets
// faster: the slowest stage sets the pace. Typical orders of magnitude, not measurements.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

// the loop of the slide as a function, for the second experiment
static double overlapped_ms(const Stages& s, int chunks) {
    double up_free = 0, gpu_free = 0, down_free = 0;
    for (int chunk = 0; chunk < chunks; ++chunk) {
        up_free = up_free + s.upload_ms;
        gpu_free = std::max(up_free, gpu_free) + s.kernel_ms;
        down_free = std::max(gpu_free, down_free) + s.download_ms;
    }
    return down_free;
}

int main() {
    Link pcie;
    const int chunks = 8;
    const int chunk_floats = 524288;                         // 2 MiB per array and per chunk
    Stages s = timeline(pcie, chunk_floats, 1, true);        // async copies need pinned memory

    // ---- the slide ----
    // three engines at once: upload DMA, the SMs, download DMA
    double up_free = 0, gpu_free = 0, down_free = 0;  // ms, when each idles
    for (int chunk = 0; chunk < chunks; ++chunk) {
        up_free = up_free + s.upload_ms;               // copy engine 1
        gpu_free = std::max(up_free, gpu_free) + s.kernel_ms;  // needs data
        down_free = std::max(gpu_free, down_free) + s.download_ms;
    }
    double serial_ms = chunks * (s.upload_ms + s.kernel_ms + s.download_ms);
    // down_free is the overlapped total: the slowest stage sets the pace
    // ---- end of the slide ----

    std::printf("%d chunks of 2 MiB per array, pinned memory (model, not measured)\n\n", chunks);
    std::printf("per chunk: upload %.3f ms, kernel %.3f ms, download %.3f ms\n", s.upload_ms, s.kernel_ms,
                s.download_ms);
    std::printf("  1 pass    serial %7.3f ms   overlapped %7.3f ms   %.2fx   (the upload sets the pace)\n",
                serial_ms, down_free, serial_ms / down_free);

    // a heavier kernel balances the stages, and the gain grows
    Stages heavy = timeline(pcie, chunk_floats, 10, true);
    double heavy_serial = chunks * (heavy.upload_ms + heavy.kernel_ms + heavy.download_ms);
    double heavy_overlap = overlapped_ms(heavy, chunks);
    std::printf(" 10 passes  serial %7.3f ms   overlapped %7.3f ms   %.2fx   (the kernel sets the pace)\n",
                heavy_serial, heavy_overlap, heavy_serial / heavy_overlap);

    std::printf("\nlatency hiding at the system level: no copy got faster, the engines stopped waiting\n");
    if (down_free > serial_ms || overlapped_ms(s, chunks) != down_free) {
        std::printf("FAIL: the pipeline model is inconsistent\n");
        return 1;
    }
    return 0;
}
