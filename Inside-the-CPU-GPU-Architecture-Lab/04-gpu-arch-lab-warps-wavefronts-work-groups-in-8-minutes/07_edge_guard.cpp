// Warps, Wavefronts and Work Groups in 8 Minutes - slide 7: the padded edge threads
// Build: make 07_edge_guard
//
// One kernel with a bounds test, run on two blocks of a 1920 x 1080 image: an interior block where every
// thread owns a pixel, and a block of the last row where rows 8 to 15 hang below the image. The counters and
// the warp map show which lanes did useful work. A model of the hardware, not a measurement.
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

// the simulator from episode 2 (only the parts this file uses)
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

struct Image {                                   // indexable with the int expressions of the slide
    std::vector<int> px;
    int& operator[](int i) { return px[static_cast<std::size_t>(i)]; }
};

static void warp_map(int by, int height) {       // '#' lane owns a pixel, '.' lane is padding
    for (int warp = 0; warp < 256 / WARP; ++warp) {
        if (warp % 4 == 0) std::cout << "   ";
        std::cout << " ";
        for (int lane = 0; lane < WARP; ++lane) {
            int tid = warp * WARP + lane;
            std::cout << (by * 16 + tid / 16 < height ? '#' : '.');
        }
        if (warp % 4 == 3) std::cout << "   warps " << warp - 3 << " to " << warp << "\n";
    }
}

static Counters run_one_block(Image& in, Image& out, int width, int height, int bx, int by) {
    // one thread of block (bx, by); tid is its local id, 0 to 255
    auto kernel = [&](int tid, Counters& c) {
        int x = bx * 16 + tid % 16;               // global pixel column
        int y = by * 16 + tid / 16;               // global pixel row
        if (x >= width || y >= height) {          // padded edge thread
            ++c.idle_lane_steps; return;          // holds a lane, no work
        }
        out[y * width + x] = 255 - in[y * width + x];   // invert one pixel
    };

    Counters c;
    run_block(kernel, 256, c);                    // 256 threads, 32 warps of 8 lanes
    return c;
}

int main() {
    const int width = 1920, height = 1080;
    Image in, out;
    in.px.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    out.px.assign(in.px.size(), -1);
    for (std::size_t i = 0; i < in.px.size(); ++i) in.px[i] = static_cast<int>(i % 256);

    Counters inner = run_one_block(in, out, width, height, 5, 10);
    std::cout << "interior block (5, 10): pixel rows 160 to 175\n";
    std::cout << "  steps (warps issued) " << inner.steps << ", idle_lane_steps " << inner.idle_lane_steps << "\n";
    warp_map(10, height);

    Counters edge = run_one_block(in, out, width, height, 5, 67);
    std::cout << "\nedge block (5, 67): pixel rows 1072 to 1087, the image ends at row 1079\n";
    std::cout << "  steps (warps issued) " << edge.steps << ", idle_lane_steps " << edge.idle_lane_steps
              << " of " << edge.steps * WARP << " lane steps\n";
    warp_map(67, height);
    std::cout << "  ids run along rows, so the padding fills whole warps here: they fail the test and finish at once\n";

    long long written = 0, wrong = 0;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            int v = out[y * width + x];
            if (v == -1) continue;
            ++written;
            if (v != 255 - in[y * width + x]) ++wrong;
        }
    std::cout << "\npixels written by the two blocks: " << written << " (256 + 128), wrong values: " << wrong << "\n";
    bool ok = wrong == 0 && written == 384 && inner.idle_lane_steps == 0 && edge.idle_lane_steps == 128;
    std::cout << (ok ? "check passed\n" : "check FAILED\n");
    return ok ? 0 : 1;
}
