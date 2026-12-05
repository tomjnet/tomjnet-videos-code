// Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 6: one tiny program: sum an array
// Build: make 06_sum_array
// The lab scripts (07 to 12) copy this file as sum.cpp and point g++, clang++, objdump, perf stat,
// taskset and gdb at it.
#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

// sum.cpp: the one function every tool in this lab looks at
long long sum(const int* data, std::size_t n) {
    long long total = 0;                 // lives in a register
    for (std::size_t i = 0; i < n; ++i)  // one predictable branch
        total += data[i];                // O(n), contiguous reads:
    return total;                        // 16 ints per cache line
}

int main() {
    // the caller fills a std::vector of 1'000'000 ints, calls sum()
    // 200 times and prints the total, so the work cannot be deleted
    const std::size_t n = 1'000'000;
    const int passes = 200;
    std::vector<int> data(n, 1);

    auto t0 = std::chrono::steady_clock::now();
    long long total = 0;
    for (int r = 0; r < passes; ++r) {
        data[0] = r;                     // every pass sees new data: the call cannot be hoisted out of the loop
        total += sum(data.data(), data.size());
    }
    auto t1 = std::chrono::steady_clock::now();

    // each pass adds n - 1 ones plus r; r runs over 0, 1, up to passes - 1
    const long long expected = static_cast<long long>(passes) * static_cast<long long>(n - 1)
                             + static_cast<long long>(passes) * (passes - 1) / 2;
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    const double elements = static_cast<double>(n) * passes;

    std::cout << "elements:  " << n << " ints, " << n * sizeof(int) / 1024 << " KiB, "
              << 64 / sizeof(int) << " per 64 byte cache line\n";
    std::cout << "passes:    " << passes << "\n";
    std::cout << "total:     " << total << " (expected " << expected << ")\n";
    std::cout << "time:      " << ms << " ms, " << ms * 1e6 / elements << " ns per element (this machine)\n";
    std::cout << "next:      bash 07_compile.sh, then 08_objdump.sh, 09_perf_stat.sh, 11_taskset.sh, 12_gdb.sh\n";
    return total == expected ? 0 : 1;
}
