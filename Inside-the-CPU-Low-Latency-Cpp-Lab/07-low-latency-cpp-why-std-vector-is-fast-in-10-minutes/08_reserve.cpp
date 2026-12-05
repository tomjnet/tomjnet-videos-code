// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 8: reserve: pay before the hot path
// Build: make 08_reserve
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <iostream>
#include <vector>

struct Tail { double median_ns; double p99_ns; double max_ns; std::size_t slow; double slow_ns; };

// times every push_back of n pushes into v (as it is: reserved or not, fresh or reused) and sorts the samples
static Tail push_tail(std::vector<int>& v, std::size_t n, std::vector<double>& ns) {
    for (std::size_t i = 0; i < n; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        v.push_back(static_cast<int>(i));
        auto t1 = std::chrono::steady_clock::now();
        ns[i] = std::chrono::duration<double, std::nano>(t1 - t0).count();
    }
    std::size_t slow = 0;                // pushes that took more than 10 microseconds, and their total time
    double slow_ns = 0.0;
    for (std::size_t i = 0; i < n; ++i)
        if (ns[i] > 10000.0) { ++slow; slow_ns += ns[i]; }
    std::sort(ns.begin(), ns.end());
    return Tail{ns[n / 2], ns[n * 99 / 100], ns[n - 1], slow, slow_ns};
}

static void report(const char* name, const Tail& t) {
    std::cout << "  " << name << "  median " << t.median_ns << " ns   p99 " << t.p99_ns << " ns   max " << t.max_ns
              << " ns   over 10 us: " << t.slow << " pushes, " << t.slow_ns / 1e6 << " ms in total\n";
}

int main() {
    const std::size_t n = 1000000;
    std::cout << "same block after n pushes (1 = yes): ";

    std::vector<int> v;
    v.reserve(n);                        // one allocation, up front
    const int* block = v.data();
    for (std::size_t i = 0; i < n; ++i)
        v.push_back(static_cast<int>(i));    // O(1), never reallocates
    // same block from the first push to the last:
    // no spike, no allocator call on the hot path
    std::cout << (v.data() == block) << "\n";    // 1
    const bool never_moved = v.data() == block;

    // the measurement of slide 7, three ways
    std::vector<double> ns(n);
    std::vector<int> a;                  // 1. no reserve: reallocation spikes
    Tail none = push_tail(a, n, ns);
    std::vector<int> b;                  // 2. reserve: no reallocation, but the pages are touched for the first time
    b.reserve(n);
    Tail reserved = push_tail(b, n, ns);
    b.clear();                           // 3. reuse: size 0, capacity kept, the block is already mapped and warm
    Tail reused = push_tail(b, n, ns);

    std::cout << "\ntime of every push_back, " << n << " pushes (this machine):\n";
    report("no reserve       ", none);
    report("reserve(n)       ", reserved);
    report("clear() and reuse", reused);
    std::cout << "read the last two columns: reserve removes the reallocations, reuse also removes the first touch of\n"
                 "new pages; a slow push that is left is the operating system interrupting the program, which is why\n"
                 "timings belong on a quiet Linux machine with the benchmark pinned to one core\n";
    return (never_moved && a.size() == n && b.size() == n) ? 0 : 1;   // timings are printed, never asserted
}
