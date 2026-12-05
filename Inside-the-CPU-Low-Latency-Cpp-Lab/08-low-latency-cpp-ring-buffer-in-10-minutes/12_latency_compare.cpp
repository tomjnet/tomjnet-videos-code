// Build a Ring Buffer in C++: Low Latency Queue Basics - slide 12: against std::queue
// Build: make 12_latency_compare
// Prints timings of this machine and asserts nothing about them; exits 1 only if the two queues disagree.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <queue>
#include <vector>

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

// the finished class of the video: slides 6 to 9 put together
template <class T, std::size_t N>
class RingBuffer {
    static_assert(N > 0 && (N & (N - 1)) == 0,
                  "capacity must be a power of two");
    std::array<T, N> buf_{};
    std::size_t head_ = 0;
    std::size_t tail_ = 0;
    std::size_t count_ = 0;
public:
    bool push(const T& value) {
        if (count_ == N) return false;
        buf_[tail_] = value;
        tail_ = (tail_ + 1) & (N - 1);
        ++count_;
        return true;
    }
    std::optional<T> pop() {
        if (count_ == 0) return std::nullopt;
        T value = buf_[head_];
        head_ = (head_ + 1) & (N - 1);
        --count_;
        return value;
    }
};

static const std::uint64_t kBurst = 1000;       // push 1000, then pop 1000
static const int kBursts = 200;

// one interface over the two queues, so both do exactly the same work
template <std::size_t N>
static bool q_push(RingBuffer<std::uint64_t, N>& q, std::uint64_t x) { return q.push(x); }
static bool q_push(std::queue<std::uint64_t>& q, std::uint64_t x) { q.push(x); return true; }
template <std::size_t N>
static std::uint64_t q_pop(RingBuffer<std::uint64_t, N>& q) { auto v = q.pop(); return v ? *v : 0; }
static std::uint64_t q_pop(std::queue<std::uint64_t>& q) { std::uint64_t x = q.front(); q.pop(); return x; }

template <class Q>
static std::uint64_t run_bursts(Q& q) {
    std::uint64_t sum = 0;
    for (int b = 0; b < kBursts; ++b) {
        for (std::uint64_t i = 0; i < kBurst; ++i) sum += q_push(q, i) ? 1u : 0u;
        for (std::uint64_t i = 0; i < kBurst; ++i) sum += q_pop(q);
    }
    return sum;
}

// the same bursts, with one steady_clock sample around every push
template <class Q>
static std::vector<double> push_latencies(Q& q) {
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(kBursts) * static_cast<std::size_t>(kBurst));   // reserved before the loop
    std::uint64_t sum = 0;
    for (int b = 0; b < kBursts; ++b) {
        for (std::uint64_t x = 0; x < kBurst; ++x) {
            auto t0 = std::chrono::steady_clock::now();
            q_push(q, x);                                                   // may allocate a block (std::deque)
            auto t1 = std::chrono::steady_clock::now();
            samples.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count());
        }
        for (std::uint64_t i = 0; i < kBurst; ++i) sum += q_pop(q);
    }
    sink(sum);
    return samples;
}

int main() {
    RingBuffer<std::uint64_t, 1024> ring;      // fixed, no allocation
    std::queue<std::uint64_t> dq;              // std::deque inside: blocks

    std::uint64_t check_ring = run_bursts(ring), check_dq = run_bursts(dq);

    // whole run: bursts of 1000 push, 1000 pop (harness of episode 3)
    auto r = bench_ns([&] { sink(run_bursts(ring)); });
    auto d = bench_ns([&] { sink(run_bursts(dq)); });

    double ops = 2.0 * static_cast<double>(kBurst) * kBursts;
    std::cout << "whole run, " << ops << " operations, median of 21 runs (this machine)\n";
    std::cout << "  RingBuffer:            " << r.median_ns / ops << " ns per operation\n";
    std::cout << "  std::queue over deque: " << d.median_ns / ops << " ns per operation\n";
    if (r.median_ns > 0.0) std::cout << "  std::queue / RingBuffer: " << d.median_ns / r.median_ns << " times\n";

    auto report = [](const char* name, std::vector<double> samples) {
        // per operation: one steady_clock sample around every push
        std::sort(samples.begin(), samples.end());
        auto median = samples[samples.size() / 2];   // the typical case
        auto worst = samples.back();                 // the tail: read this
        auto p99 = samples[samples.size() * 99 / 100];
        std::cout << "  " << name << " median " << median << " ns, p99 " << p99 << " ns, max " << worst << " ns\n";
    };
    std::cout << "one push at a time, " << kBurst * static_cast<std::uint64_t>(kBursts) << " samples each (this machine)\n";
    report("RingBuffer:           ", push_latencies(ring));
    report("std::queue over deque:", push_latencies(dq));
    std::cout << "the clock costs more than a push, so the medians are mostly the clock (on Windows its tick is\n"
                 "100 ns); the max is the tail: an allocation, a page fault or the OS taking the core away.\n"
                 "Run it several times, pinned with taskset on real Linux hardware, and read your own numbers.\n";
    return check_ring == check_dq ? 0 : 1;     // same values out of both queues is the only thing we assert
}
