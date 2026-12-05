// Warps, Wavefronts and Work Groups in 8 Minutes - slide 4: hardware side: a block is cut into warps
// Build: make 04_block_to_warps
//
// The hardware view of one block: the 2D block becomes a line of local thread ids, and the line is cut every
// `lanes` threads. Prints the warp and the lane of a few threads, and a map of the first rows of the block.
#include <iomanip>
#include <iostream>

struct Dim2 { int x; int y; };

// hardware hierarchy: the block is linearized, then cut into warps
int local_tid(int tx, int ty, Dim2 block) { return ty * block.x + tx; }

int warps_per_block(Dim2 block, int lanes) {
    int threads = block.x * block.y;          // 16 x 16 = 256
    return (threads + lanes - 1) / lanes;     // 32 lanes: 8 warps
}
// warp of a thread = local_tid / lanes, its lane = local_tid % lanes

static void where(int tx, int ty, Dim2 block, int lanes) {
    int tid = local_tid(tx, ty, block);
    std::cout << "  thread (tx " << std::setw(2) << tx << ", ty " << std::setw(2) << ty << "): local tid "
              << std::setw(3) << tid << " -> warp " << std::setw(2) << tid / lanes << ", lane "
              << std::setw(2) << tid % lanes << "\n";
}

static void warp_map(Dim2 block, int lanes, int rows) {
    std::cout << "  warp number of every thread, first " << rows << " rows of the block, " << lanes << " lanes:\n";
    for (int ty = 0; ty < rows; ++ty) {
        std::cout << "    ty " << std::setw(2) << ty << ":";
        for (int tx = 0; tx < block.x; ++tx) std::cout << std::setw(3) << local_tid(tx, ty, block) / lanes;
        std::cout << "\n";
    }
}

int main() {
    Dim2 block{16, 16};
    std::cout << "block 16 x 16 = " << block.x * block.y << " threads\n";
    std::cout << "  model, 8 lanes per warp:              " << warps_per_block(block, 8) << " warps\n";
    std::cout << "  32 lanes per warp (NVIDIA, for example): " << warps_per_block(block, 32) << " warps\n";
    std::cout << "  16 lanes per warp (one subgroup size):  " << warps_per_block(block, 16) << " warps\n\n";

    std::cout << "model, 8 lanes:\n";
    where(0, 0, block, 8);
    where(7, 0, block, 8);
    where(8, 0, block, 8);                     // same row, next warp
    where(0, 1, block, 8);
    where(15, 15, block, 8);
    std::cout << "32 lanes:\n";
    where(15, 0, block, 32);
    where(0, 1, block, 32);                    // the next row is still warp 0: a warp is two rows of 16
    where(0, 2, block, 32);
    where(15, 15, block, 32);
    std::cout << "\n";

    warp_map(block, 8, 3);
    warp_map(block, 32, 5);
    std::cout << "  neighbours in x share a warp; neighbours in y usually do not\n\n";

    Dim2 odd{10, 10};                          // not a multiple of the warp: the last warp is partly empty
    int warps = warps_per_block(odd, 32);
    std::cout << "block 10 x 10 = 100 threads, 32 lanes: " << warps << " warps, "
              << warps * 32 - odd.x * odd.y << " lanes of the last warp hold no thread\n";
    return 0;
}
