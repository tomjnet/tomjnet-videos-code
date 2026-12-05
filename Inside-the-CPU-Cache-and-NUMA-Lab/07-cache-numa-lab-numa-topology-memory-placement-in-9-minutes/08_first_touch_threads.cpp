// NUMA Topology and Memory Placement in 9 Minutes - slide 8: the fix: initialize where you compute
// Build: make 08_first_touch_threads
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iostream>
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

static long long sum(const char* p, std::size_t len) {
    long long s = 0;
    for (std::size_t i = 0; i < len; ++i) s += p[i];
    return s;
}

// one timed read pass over a half that is already placed: the fastest of five
static void read_again(const char* p, std::size_t len, double& best_ms, std::string& ran_on) {
    best_ms = 1e300;
    long long total = 0;
    for (int r = 0; r < 5; ++r) {
        const auto t0 = std::chrono::steady_clock::now();
        total = sum(p, len);
        const auto t1 = std::chrono::steady_clock::now();
        best_ms = std::min(best_ms, std::chrono::duration<double, std::milli>(t1 - t0).count());
    }
    ran_on = where() + (total == static_cast<long long>(len) ? "" : " (wrong sum)");
}

int main() {
    const std::size_t n = std::size_t{1} << 26;        // 64 MiB, as on slide 7
    std::cout << "main runs on " << where() << " and touches nothing\n";

    // each worker writes its own half first: its pages land
    // on its own node, then it reads them back locally
    auto work = [](char* p, std::size_t len, long long& out) {
        std::memset(p, 1, len);            // first touch: my node
        out = sum(p, len);                 // local reads
    };
    char* buf = static_cast<char*>(std::malloc(n));   // untouched
    if (buf == nullptr) {
        std::cout << "malloc of 64 MiB failed: nothing to show\n";
        return 0;
    }
    long long ra = 0, rb = 0;
    std::thread a(work, buf, n / 2, std::ref(ra));
    std::thread b(work, buf + n / 2, n / 2, std::ref(rb));
    a.join(); b.join();                    // ra + rb == n

    const bool ok = ra + rb == static_cast<long long>(n);
    std::cout << "ra " << ra << " + rb " << rb << " == n: " << (ok ? "yes" : "NO") << '\n';

    // the measurement of slide 7 again, now that every half was first touched by a worker
    double ms_a = 0.0, ms_b = 0.0;
    std::string on_a, on_b;
    std::thread c(read_again, buf, n / 2, std::ref(ms_a), std::ref(on_a));
    std::thread d(read_again, buf + n / 2, n / 2, std::ref(ms_b), std::ref(on_b));
    c.join(); d.join();
    std::free(buf);

    std::cout << "  reader 0 (" << on_a << "): best pass " << ms_a << " ms\n"
              << "  reader 1 (" << on_b << "): best pass " << ms_b << " ms\n";
    if (ms_a > 0.0 && ms_b > 0.0)
        std::cout << "slower half / faster half on this machine: " << std::max(ms_a, ms_b) / std::min(ms_a, ms_b) << '\n';
    std::cout << "one node: same numbers as 07, nothing to win\n"
              << "two nodes: each half now lives where its first writer ran, so a reader on that node stays\n"
              << "local. Nothing pins the readers here: if the scheduler moves one, its memory stays behind.\n"
              << "That is the next episode: CPU pinning\n";
    return ok ? 0 : 1;
}
