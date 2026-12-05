// Inside the CPU: What We Built in Low Latency C++ - slide 3: the capstone: every lesson in one program
// Build: make 03_capstone_ring
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <vector>

// the harness of episode 3
static volatile std::uint64_t g_sink = 0;
static void sink(std::uint64_t x) { g_sink = g_sink + x; }   // keeps the result alive: the loop cannot be deleted

struct BenchResult { double min_ns; double median_ns; };

template <class F>
static BenchResult bench_ns(F&& f, int warmup = 3, int repeats = 21) {
    for (int i = 0; i < warmup; ++i) f();                     // warm up: caches, branch predictor, page faults
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(repeats));
    for (int i = 0; i < repeats; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        f();
        auto t1 = std::chrono::steady_clock::now();
        samples.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count());
    }
    std::sort(samples.begin(), samples.end());
    return BenchResult{samples.front(), samples[samples.size() / 2]};
}

// the ring buffer of episode 8, minimal: fixed storage, head, tail, count
template <class T, std::size_t N>
class RingBuffer {
    static_assert(N != 0 && (N & (N - 1)) == 0, "N must be a power of two");
    std::array<T, N> data_{};            // contiguous, inside the object: no allocation, ever
    std::size_t head_ = 0;               // next slot to read
    std::size_t tail_ = 0;               // next slot to write
    std::size_t count_ = 0;

public:
    bool push(const T& x) {              // O(1); false when full
        if (count_ == N) return false;
        data_[tail_] = x;
        tail_ = (tail_ + 1) & (N - 1);   // wrap without a division
        ++count_;
        return true;
    }
    bool pop(T& out) {                   // O(1); false when empty
        if (count_ == 0) return false;
        out = data_[head_];
        head_ = (head_ + 1) & (N - 1);
        --count_;
        return true;
    }
    std::size_t size() const { return count_; }
};

// FIFO order across the wrap point: push 5, pop 5, many times, so head and tail go around the ring
static bool keeps_order() {
    RingBuffer<int, 8> q;
    int expected = 0, next = 0, got = 0;
    for (int round = 0; round < 100; ++round) {
        for (int i = 0; i < 5; ++i) if (!q.push(next++)) return false;
        for (int i = 0; i < 5; ++i) if (!q.pop(got) || got != expected++) return false;
    }
    return q.size() == 0;
}

int main() {
    if (!keeps_order()) {
        std::cout << "FIFO order broken across the wrap point\n";
        return 1;
    }

    RingBuffer<std::uint64_t, 1024> q;     // std::array, N a power of two
    std::uint64_t in = 0, out = 0, v = 0, next = 0;

    auto r = bench_ns([&] {                // warm up, repeat, sort
        for (int round = 0; round < 1000; ++round) {
            while (q.push(next)) in += next++;  // O(1), no allocation
            while (q.pop(v)) out += v;          // O(1), wraps: & (N - 1)
        }
        sink(out);                         // the loop cannot be deleted
    });
    if (in != out) return 1;               // correctness first: none lost
    // then read r.min_ns and r.median_ns: your machine, your numbers

    const double pairs = 1000.0 * 1024.0;  // push and pop pairs per timed run
    std::cout << "FIFO order kept across the wrap point: true\n";
    std::cout << "values pushed and popped: " << next << ", lost: 0 (sum in == sum out)\n";
    std::cout << "left in the buffer: " << q.size() << "\n";
    std::cout << "one run (1000 rounds of fill and drain), this machine:\n";
    std::cout << "  min:    " << r.min_ns << " ns, " << r.min_ns / pairs << " ns per push and pop\n";
    std::cout << "  median: " << r.median_ns << " ns, " << r.median_ns / pairs << " ns per push and pop\n";
    std::cout << "pin it to one core on real Linux hardware for stable numbers: taskset -c 2 ./03_capstone_ring\n";
    return 0;
}
