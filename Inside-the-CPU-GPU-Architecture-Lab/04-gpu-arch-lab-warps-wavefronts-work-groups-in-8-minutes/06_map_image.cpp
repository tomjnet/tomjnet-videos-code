// Warps, Wavefronts and Work Groups in 8 Minutes - slide 6: map a 1920 by 1080 image
// Build: make 06_map_image
//
// The whole launch of a full HD image as integer arithmetic: blocks, threads, pixels, padded threads, warps.
// Change `image` and `block` and read your own numbers. The counts are a model, not a measurement.
#include <iostream>

struct Dim2 { int x; int y; };

static Dim2 blocks_for(Dim2 image, Dim2 block) {              // slide 3
    return { (image.x + block.x - 1) / block.x, (image.y + block.y - 1) / block.y };
}

static int warps_per_block(Dim2 block, int lanes) {           // slide 4
    int threads = block.x * block.y;
    return (threads + lanes - 1) / lanes;
}

int main() {
    Dim2 image{1920, 1080}, block{16, 16};
    Dim2 grid = blocks_for(image, block);             // 120 x 68 blocks
    long long blocks  = 1LL * grid.x * grid.y;        // 8160
    long long threads = blocks * block.x * block.y;   // 2088960 launched
    long long pixels  = 1LL * image.x * image.y;      // 2073600 needed
    long long padded  = threads - pixels;             // 15360 do nothing
    // 1080 / 16 = 67.5: the last row of blocks hangs 8 rows below
    long long warps = blocks * warps_per_block(block, 32);   // 65280

    std::cout << "image " << image.x << " x " << image.y << ", block " << block.x << " x " << block.y << "\n";
    std::cout << "  grid             " << grid.x << " x " << grid.y << " blocks\n";
    std::cout << "  blocks           " << blocks << "\n";
    std::cout << "  threads launched " << threads << "\n";
    std::cout << "  pixels needed    " << pixels << "\n";
    std::cout << "  padded threads   " << padded << " (" << 100.0 * static_cast<double>(padded) / static_cast<double>(threads)
              << " percent of the launch)\n";
    std::cout << "  warps, 32 lanes  " << warps << "\n";
    std::cout << "  warps, 8 lanes   " << blocks * warps_per_block(block, 8) << " (the model)\n";

    int covered_rows = grid.y * block.y;              // 68 * 16 = 1088 rows of threads
    int covered_cols = grid.x * block.x;              // 120 * 16 = 1920 columns of threads
    std::cout << "  the grid covers " << covered_cols << " x " << covered_rows << " threads: "
              << covered_cols - image.x << " extra columns, " << covered_rows - image.y << " extra rows\n";
    std::cout << "  check: " << covered_rows - image.y << " rows x " << image.x << " columns = "
              << 1LL * (covered_rows - image.y) * image.x << " padded threads\n";
    return padded == 1LL * (covered_rows - image.y) * image.x ? 0 : 1;
}
