// CPU Pinning and a Complete Latency Experiment - slide 3: sched_setaffinity: pin the thread
// Build: make 03_pin_thread
#include <cstdio>
#include <iostream>
#include <thread>

#if defined(__linux__)
#include <sched.h>

// how many CPUs the affinity mask of the calling thread allows right now
static int allowed_cpus() {
    cpu_set_t mask;
    CPU_ZERO(&mask);
    if (sched_getaffinity(0, sizeof(mask), &mask) != 0) return -1;
    return CPU_COUNT(&mask);
}
#endif

int main() {
    std::cout << "logical CPUs reported by the C++ runtime: " << std::thread::hardware_concurrency() << '\n';

#if defined(__linux__)
    std::cout << "before: the mask allows " << allowed_cpus() << " CPUs, running on CPU " << sched_getcpu() << '\n';

    // Pin the calling thread to one CPU: one system call, made once.
    cpu_set_t set;
    CPU_ZERO(&set);                        // empty mask
    CPU_SET(2, &set);                      // allow CPU 2 only
    if (sched_setaffinity(0, sizeof(set), &set) != 0) {   // 0 = me
        std::perror("sched_setaffinity");  // refused: print, keep going
    }
    // From here on: no migrations, the L1 and L2 of CPU 2 stay warm.
    std::cout << "running on CPU " << sched_getcpu() << '\n';

    std::cout << "after:  the mask allows " << allowed_cpus() << " CPU(s)\n";
    std::cout << "a refused call (fewer than 3 CPUs, a cgroup, a container) leaves the old mask in place:\n"
                 "the program keeps running, only unpinned\n";
#else
    std::cout << "this sample needs Linux: it would pin the calling thread to CPU 2 with sched_setaffinity\n"
                 "and print the CPU count of the affinity mask before (all of them) and after (one)\n";
#endif
    return 0;
}
