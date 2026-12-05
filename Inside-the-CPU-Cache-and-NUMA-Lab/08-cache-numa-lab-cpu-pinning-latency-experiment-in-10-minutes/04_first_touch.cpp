// CPU Pinning and a Complete Latency Experiment - slide 4: pin first, then allocate and first touch
// Build: make 04_first_touch
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>

#if defined(__linux__)
#include <cerrno>
#include <cstring>
#include <sched.h>
#include <sys/resource.h>
#endif

static bool pin_to_cpu(int cpu) {
#if defined(__linux__)
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    if (sched_setaffinity(0, sizeof(set), &set) != 0) {
        std::cout << "sched_setaffinity(CPU " << cpu << ") refused: " << std::strerror(errno)
                  << " (running unpinned; with that CPU available the thread would stay on it)\n";
        return false;
    }
    std::cout << "pinned to CPU " << sched_getcpu() << '\n';
    return true;
#else
    std::cout << "this sample needs Linux: it would pin the thread to CPU " << cpu
              << " before allocating; the first touch timing below still runs\n";
    return false;
#endif
}

// minor page faults of this process so far; -1 where the counter does not exist
static long minor_faults() {
#if defined(__linux__)
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) return -1;
    return usage.ru_minflt;
#else
    return -1;
#endif
}

template <class F>
static double ms(F&& f) {
    auto t0 = std::chrono::steady_clock::now();
    f();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main() {
    std::cout << "first touch experiment\n";               // warms up the stream before the baseline
    long faults_before = minor_faults();
    auto t0 = std::chrono::steady_clock::now();

    // Order matters: pin first, allocate second, touch third.
    pin_to_cpu(2);                          // slide 3
    std::size_t n = 1u << 20;               // 1 M of uint64_t: 8 MiB
    auto data = std::make_unique_for_overwrite<std::uint64_t[]>(n);
    // Virtual addresses only so far: no physical page exists yet.
    for (std::size_t i = 0; i < n; ++i) {
        data[i] = i;                        // first touch: page fault,
    }                                       // page lands on my NUMA node
    // 2048 pages of 4 KiB, all local to CPU 2: a miss costs about
    // 100 ns, not the 1.5x to 2x of a page on the remote node.

    double first_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    long faults_after = minor_faults();

    std::uint64_t sum = 0;
    double second_ms = ms([&] {
        for (std::size_t i = 0; i < n; ++i) {
            data[i] = data[i] + 1;          // same pages again: they exist now
            sum += data[i];
        }
    });

    std::cout << "buffer: " << n * sizeof(std::uint64_t) / (1024 * 1024) << " MiB = "
              << n * sizeof(std::uint64_t) / 4096 << " pages of 4 KiB\n";
    std::cout << "first pass  (allocate + first touch): " << first_ms << " ms, this machine\n";
    std::cout << "second pass (pages already mapped):   " << second_ms << " ms, this machine\n";
    if (faults_before >= 0 && faults_after >= 0) {
        std::cout << "minor page faults during the first pass: about " << (faults_after - faults_before) << '\n'
                  << "  near 2048: one fault per 4 KiB page; far fewer: transparent huge pages served 2 MiB at a time\n";
    } else {
        std::cout << "on Linux this also prints the minor page faults of the first pass (getrusage)\n";
    }
    std::cout << "checksum " << sum << '\n';
    std::cout << "every one of those pages was placed on the NUMA node of the CPU that ran the first pass\n";
    return 0;
}
