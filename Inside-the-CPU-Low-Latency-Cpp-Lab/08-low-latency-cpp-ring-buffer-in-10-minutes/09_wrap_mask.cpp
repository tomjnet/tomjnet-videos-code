// Build a Ring Buffer in C++: Low Latency Queue Basics - slide 9: the wrap: % n or & (n - 1)
// Build: make 09_wrap_mask
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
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

// the two wraps of the slide, on the tail index of a ring of capacity N
template <std::size_t N>
struct Tail {
    static_assert(N > 0 && (N & (N - 1)) == 0,
                  "capacity must be a power of two");
    std::size_t tail_ = 0;

    void step_mod() {
        tail_ = (tail_ + 1) % N;         // any N: a division if N is unknown
    }
    void step_mask() {
        tail_ = (tail_ + 1) & (N - 1);   // power of two: one AND
    }
};
// Tail<6> bad;   // does not compile: "capacity must be a power of two"

// N = 8: 7 + 1 = 0b1000, and 0b1000 & 0b0111 = 0: wrapped
// N is a compile time constant here: at -O2 the compiler turns
// % 8 into the AND by itself; check with objdump (episode 4)

static const int kSteps = 2000000;

// n is only known at run time here, so % n has to be a real division
static std::uint64_t walk_mod_runtime(std::size_t n) {
    std::size_t i = 0;
    std::uint64_t sum = 0;
    for (int s = 0; s < kSteps; ++s) { i = (i + 1) % n; sum += i; }
    return sum;
}
static std::uint64_t walk_mask_runtime(std::size_t n) {
    std::size_t i = 0;
    std::uint64_t sum = 0;
    for (int s = 0; s < kSteps; ++s) { i = (i + 1) & (n - 1); sum += i; }
    return sum;
}
static std::uint64_t walk_mod_constant() {
    Tail<8> t;
    std::uint64_t sum = 0;
    for (int s = 0; s < kSteps; ++s) { t.step_mod(); sum += t.tail_; }
    return sum;
}

int main() {
    Tail<8> a, b;
    bool same = true;
    std::cout << "tail_ after each step, % 8 and & 7:";
    for (int s = 0; s < 10; ++s) {
        a.step_mod();
        b.step_mask();
        same = same && a.tail_ == b.tail_;
        std::cout << " " << a.tail_ << "/" << b.tail_;
    }
    std::cout << "\n(7 + 1) & 7 = " << ((7 + 1) & 7) << ": the wrap to slot 0\n";

    volatile std::size_t runtime_n = 8;         // volatile: the compiler cannot treat it as a constant
    std::size_t n = runtime_n;
    std::uint64_t s1 = walk_mod_runtime(n), s2 = walk_mask_runtime(n), s3 = walk_mod_constant();
    same = same && s1 == s2 && s2 == s3;

    BenchResult mod_rt = bench_ns([&] { sink(walk_mod_runtime(n)); });
    BenchResult mask_rt = bench_ns([&] { sink(walk_mask_runtime(n)); });
    BenchResult mod_ct = bench_ns([&] { sink(walk_mod_constant()); });
    double steps = static_cast<double>(kSteps);
    std::cout << "per step, median of 21 runs (this machine)\n";
    std::cout << "  % n, n known only at run time: " << mod_rt.median_ns / steps << " ns (a division)\n";
    std::cout << "  & (n - 1), same run time n:    " << mask_rt.median_ns / steps << " ns (an AND)\n";
    std::cout << "  % 8, N a compile time constant: " << mod_ct.median_ns / steps << " ns (the compiler emits the AND)\n";
    if (mask_rt.median_ns > 0.0) std::cout << "  division / AND: " << mod_rt.median_ns / mask_rt.median_ns << " times\n";
    std::cout << "check the third line yourself: g++ -O2 -S -masm=intel 09_wrap_mask.cpp -o - | grep -n div\n";
    return same ? 0 : 1;                        // the two wraps must agree; the timings assert nothing
}
