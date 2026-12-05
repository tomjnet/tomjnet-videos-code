// TPUs and AI Accelerators in 7 Minutes - slide 7: execution shapes: cpu, gpu, tensor accelerator
// Build: make 07_execution_shapes
#include <iomanip>
#include <iostream>

// the same n x n matmul on three execution shapes: a model
struct Shape { const char* device; const char* unit; int lanes; };
const Shape shapes[] = {
    {"CPU",    "fast cores with SIMD, deep caches",      16},
    {"GPU",    "threads in kernels the host launches", 4096},
    {"tensor", "fixed MAC grid, compiler scheduled",  65536},
};
// steps in time = n*n*n / lanes, while memory keeps the lanes fed
double steps(int n, int lanes) { return 1.0 * n * n * n / lanes; }

int main() {
    std::cout << "execution shapes (round numbers for the model, not a datasheet):\n";
    for (const Shape& s : shapes)
        std::cout << "  " << std::left << std::setw(8) << s.device << std::right << std::setw(6) << s.lanes
                  << " lanes  " << s.unit << '\n';

    std::cout << "\nsteps in time for one n x n product = n*n*n / lanes:\n";
    std::cout << "       n          MAC steps";
    for (const Shape& s : shapes) std::cout << std::setw(14) << s.device;
    std::cout << '\n' << std::fixed << std::setprecision(0);
    for (int n : {16, 64, 512, 4096}) {
        std::cout << std::setw(8) << n << std::setw(19) << 1.0 * n * n * n;
        for (const Shape& s : shapes) std::cout << std::setw(14) << steps(n, s.lanes);
        std::cout << '\n';
    }

    std::cout << "\nhow to read it:\n";
    std::cout << "  n = 16 has 4096 MAC steps: most lanes of the big devices stay empty,\n";
    std::cout << "  and shipping the data costs more than the math. The CPU wins.\n";
    std::cout << "  n = 4096 keeps every lane busy, if memory can feed them: the division\n";
    std::cout << "  only holds while the data arrives on time, which is the job of the\n";
    std::cout << "  caches (CPU), the tiling library (GPU) or the graph compiler (tensor).\n";
    return 0;
}
