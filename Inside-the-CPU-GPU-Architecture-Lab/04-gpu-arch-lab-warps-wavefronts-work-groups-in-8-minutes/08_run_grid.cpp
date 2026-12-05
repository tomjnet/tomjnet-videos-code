// Warps, Wavefronts and Work Groups in 8 Minutes - slide 8: run the whole grid in the simulator
// Build: make 08_run_grid
//
// Every block of the 1920 x 1080 launch goes through the SIMT simulator. The counters must match the
// arithmetic of slide 6: 261120 warps issued, 15360 idle lane steps. The same run on a small image shows
// how large the padding share can get. A model of the hardware, not a measurement.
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

struct Dim2 { int x; int y; };

static Dim2 blocks_for(Dim2 image, Dim2 block) {              // slide 3
    return { (image.x + block.x - 1) / block.x, (image.y + block.y - 1) / block.y };
}

static bool run_image(int width, int height) {
    std::vector<int> in(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    std::vector<int> out(in.size(), -1);
    for (std::size_t i = 0; i < in.size(); ++i) in[i] = static_cast<int>(i % 256);

    auto make_kernel = [&](int bx, int by) {                  // the kernel of slide 7, bound to one block
        return [&in, &out, width, height, bx, by](int tid, Counters& c) {
            int x = bx * 16 + tid % 16;
            int y = by * 16 + tid / 16;
            if (x >= width || y >= height) { ++c.idle_lane_steps; return; }
            std::size_t i = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x);
            out[i] = 255 - in[i];
        };
    };
    Dim2 grid = blocks_for(Dim2{width, height}, Dim2{16, 16});

    // every block goes through the simulator from episode 2, unchanged
    Counters c;
    for (int by = 0; by < grid.y; ++by)
        for (int bx = 0; bx < grid.x; ++bx)
            run_block(make_kernel(bx, by), 256, c);   // 32 warps of 8
    // steps           = 8160 blocks x 32 warps = 261120
    // idle_lane_steps = 15360: the padded threads below row 1079
    // useful lanes    = 2073600 of 2088960: 99.3 percent

    long long wrong = 0;
    for (std::size_t i = 0; i < in.size(); ++i) if (out[i] != 255 - in[i]) ++wrong;

    std::uint64_t blocks = static_cast<std::uint64_t>(grid.x) * static_cast<std::uint64_t>(grid.y);
    std::uint64_t lane_steps = c.steps * WARP;
    std::uint64_t pixels = static_cast<std::uint64_t>(in.size());
    std::cout << "image " << width << " x " << height << ", blocks 16 x 16, grid " << grid.x << " x " << grid.y << "\n";
    std::cout << "  blocks            " << blocks << "\n";
    std::cout << "  steps             " << c.steps << " (warps issued: blocks x 32)\n";
    std::cout << "  lane steps        " << lane_steps << " (threads launched)\n";
    std::cout << "  idle_lane_steps   " << c.idle_lane_steps << " (predicted: " << lane_steps - pixels << ")\n";
    std::cout << "  useful lanes      " << 100.0 * static_cast<double>(lane_steps - c.idle_lane_steps) / static_cast<double>(lane_steps)
              << " percent\n";
    std::cout << "  wrong pixels      " << wrong << "\n";
    return wrong == 0 && c.steps == blocks * 32 && c.idle_lane_steps == lane_steps - pixels;
}

int main() {
    bool ok = run_image(1920, 1080);             // the launch of the slides: the edge is cheap
    std::cout << "\n";
    ok = run_image(100, 40) && ok;               // a small image: the same kind of padding is a big share
    std::cout << "\n";
    ok = run_image(17, 17) && ok;                // one pixel past a block in x and y: three blocks of padding
    std::cout << "\n" << (ok ? "counters match the arithmetic\n" : "MISMATCH\n");
    return ok ? 0 : 1;
}
