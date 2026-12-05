// Warps, Wavefronts and Work Groups in 8 Minutes - slide 3: software side: grid, blocks, threads
// Build: make 03_grid_blocks_threads
//
// The software hierarchy as integer arithmetic: how many blocks cover an image, and which pixel a thread owns.
// The last part launches a small grid thread by thread and proves that every pixel is covered exactly once.
#include <cstddef>
#include <iostream>
#include <vector>

struct Dim2 { int x; int y; };

// software hierarchy: a grid of blocks, a block of threads
Dim2 blocks_for(Dim2 image, Dim2 block) {
    return { (image.x + block.x - 1) / block.x,     // round up: the
             (image.y + block.y - 1) / block.y };   // grid covers it
}

// global id of a thread: block index * block size + local id
int global_id(int block_idx, int block_size, int local_id) {
    return block_idx * block_size + local_id;
}

static void show(Dim2 image, Dim2 block) {
    Dim2 grid = blocks_for(image, block);
    std::cout << "  image " << image.x << " x " << image.y << ", block " << block.x << " x " << block.y
              << ": grid " << grid.x << " x " << grid.y << " = " << 1LL * grid.x * grid.y << " blocks, "
              << block.x * block.y << " threads per block\n";
}

int main() {
    std::cout << "blocks needed (image size over block size, rounded up):\n";
    show(Dim2{1920, 1080}, Dim2{16, 16});
    show(Dim2{1920, 1080}, Dim2{32, 32});
    show(Dim2{1000, 1000}, Dim2{16, 16});
    show(Dim2{4096, 1}, Dim2{256, 1});               // a 1D launch is a block with y = 1

    std::cout << "\nglobal id = block index * block size + local id:\n";
    std::cout << "  block 0, local 0    -> " << global_id(0, 16, 0) << "\n";
    std::cout << "  block 1, local 0    -> " << global_id(1, 16, 0) << "\n";
    std::cout << "  block 119, local 15 -> " << global_id(119, 16, 15) << " (last pixel column of 1920)\n";
    std::cout << "  block 67, local 8   -> " << global_id(67, 16, 8) << " (first row below a 1080 row image)\n";

    // launch a small grid thread by thread: every pixel must be reached exactly once
    Dim2 image{50, 30}, block{16, 16};
    Dim2 grid = blocks_for(image, block);
    std::vector<int> hits(static_cast<std::size_t>(image.x) * static_cast<std::size_t>(image.y), 0);
    long long launched = 0, outside = 0;
    for (int by = 0; by < grid.y; ++by)
        for (int bx = 0; bx < grid.x; ++bx)                  // blocks are independent: any order works
            for (int ty = 0; ty < block.y; ++ty)
                for (int tx = 0; tx < block.x; ++tx) {
                    int x = global_id(bx, block.x, tx);
                    int y = global_id(by, block.y, ty);
                    ++launched;
                    if (x >= image.x || y >= image.y) { ++outside; continue; }
                    ++hits[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.x) + static_cast<std::size_t>(x)];
                }
    long long wrong = 0;
    for (int h : hits) if (h != 1) ++wrong;
    std::cout << "\nsmall launch, image 50 x 30 with 16 x 16 blocks: grid " << grid.x << " x " << grid.y << "\n";
    std::cout << "  threads launched: " << launched << ", pixels: " << hits.size() << ", threads outside: " << outside << "\n";
    std::cout << "  pixels not covered exactly once: " << wrong << "\n";
    return wrong == 0 ? 0 : 1;
}
