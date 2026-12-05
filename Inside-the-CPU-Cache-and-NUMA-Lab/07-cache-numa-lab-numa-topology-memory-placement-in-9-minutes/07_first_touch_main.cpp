// NUMA Topology and Memory Placement in 9 Minutes - slide 7: the first touch bug
// Build: make 07_first_touch_main
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

#if defined(__linux__)
#include <fstream>
#include <sched.h>

// true when the cpulist text ("0-15,32-47") contains that logical CPU
static bool list_has_cpu(const std::string& list, int cpu) {
    std::size_t pos = 0;
    while (pos < list.size()) {
        std::size_t comma = list.find(',', pos);
        if (comma == std::string::npos) comma = list.size();
        const std::string part = list.substr(pos, comma - pos);
        const std::size_t dash = part.find('-');
        if (!part.empty()) {
            const int first = std::stoi(part.substr(0, dash));
            const int last = dash == std::string::npos ? first : std::stoi(part.substr(dash + 1));
            if (first <= cpu && cpu <= last) return true;
        }
        pos = comma + 1;
    }
    return false;
}

// where the calling thread runs right now: logical CPU from sched_getcpu, node from sysfs
static std::string where() {
    const int cpu = sched_getcpu();
    if (cpu < 0) return "cpu unknown";
    for (int n = 0; n < 64; ++n) {
        std::ifstream f("/sys/devices/system/node/node" + std::to_string(n) + "/cpulist");
        if (!f) break;
        std::string list;
        std::getline(f, list);
        if (list_has_cpu(list, cpu)) return "cpu " + std::to_string(cpu) + ", node " + std::to_string(n);
    }
    return "cpu " + std::to_string(cpu) + ", node unknown";
}
#else
static std::string where() { return "cpu and node unknown: needs Linux"; }
#endif

static std::mutex g_print;
static std::atomic<int> g_slot{0};
static double g_best_ms[2] = {0.0, 0.0};
static long long g_sum[2] = {0, 0};

static long long sum(const char* p, std::size_t len) {
    long long s = 0;
    for (std::size_t i = 0; i < len; ++i) s += p[i];
    return s;
}

// sums one half five times, keeps the fastest pass and says where the thread ran
static void sum_half(const char* p, std::size_t len) {
    const int slot = g_slot.fetch_add(1);
    double best = 1e300;
    long long total = 0;
    for (int r = 0; r < 5; ++r) {
        const auto t0 = std::chrono::steady_clock::now();
        total = sum(p, len);
        const auto t1 = std::chrono::steady_clock::now();
        best = std::min(best, std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    g_best_ms[slot] = best;
    g_sum[slot] = total;
    const std::lock_guard<std::mutex> lock(g_print);
    std::cout << "  worker " << slot << " (" << where() << "): sum " << total << ", best pass " << best << " ms\n";
}

int main() {
    std::cout << "main runs on " << where() << " and touches every page first\n";

    // malloc only reserves addresses: no page has a node yet
    const std::size_t n = std::size_t{1} << 26;        // 64 MiB
    char* buf = static_cast<char*>(std::malloc(n));
    if (buf == nullptr) {
        std::cout << "malloc of 64 MiB failed: nothing to show\n";
        return 0;
    }
    // BUG: main touches every page, so every page lands on
    // the node where main runs: first touch
    std::memset(buf, 1, n);
    // a worker on the other socket now reads remote memory
    std::thread a(sum_half, buf, n / 2);               // local
    std::thread b(sum_half, buf + n / 2, n / 2);       // remote
    a.join(); b.join();
    std::free(buf);

    const bool ok = g_sum[0] + g_sum[1] == static_cast<long long>(n);
    std::cout << "check: the two sums add up to n: " << (ok ? "yes" : "NO") << '\n';
    if (g_best_ms[0] > 0.0 && g_best_ms[1] > 0.0) {
        const double slow = std::max(g_best_ms[0], g_best_ms[1]);
        const double fast = std::min(g_best_ms[0], g_best_ms[1]);
        std::cout << "slower half / faster half on this machine: " << slow / fast << '\n';
    }
    std::cout << "one node (WSL, a laptop): both halves are local, the ratio stays near 1\n"
              << "two nodes: a worker that runs on the other node reads every page across the link,\n"
              << "typically 1.3 to 2 times slower. The threads are not pinned here: force the remote case\n"
              << "with 09_numactl_bind.sh, and see the next episode for pinning\n";
    return ok ? 0 : 1;
}
