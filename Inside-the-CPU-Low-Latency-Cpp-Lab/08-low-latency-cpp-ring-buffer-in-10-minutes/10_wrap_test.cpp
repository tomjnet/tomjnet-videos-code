// Build a Ring Buffer in C++: Low Latency Queue Basics - slide 10: test it through the wrap
// Build: make 10_wrap_test
// Correctness program: exits 1 if any value is lost, duplicated or reordered.
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>

// the finished class of the video: slides 6 to 9 put together
template <class T, std::size_t N>
class RingBuffer {
    static_assert(N > 0 && (N & (N - 1)) == 0,
                  "capacity must be a power of two");
    std::array<T, N> buf_{};   // N slots, contiguous, no heap
    std::size_t head_ = 0;     // index of the oldest element
    std::size_t tail_ = 0;     // index of the next free slot
    std::size_t count_ = 0;    // how many elements are stored
public:
    bool push(const T& value) {                 // O(1), never blocks, never allocates
        if (count_ == N) return false;
        buf_[tail_] = value;
        tail_ = (tail_ + 1) & (N - 1);
        ++count_;
        return true;
    }
    std::optional<T> pop() {                    // O(1), nothing shifts
        if (count_ == 0) return std::nullopt;
        T value = buf_[head_];
        head_ = (head_ + 1) & (N - 1);
        --count_;
        return value;
    }
    const T& front() const { return buf_[head_]; }
    bool empty() const { return count_ == 0; }
    bool full() const { return count_ == N; }
    std::size_t size() const { return count_; }
    static constexpr std::size_t capacity() { return N; }
};

int main() {
    RingBuffer<std::uint64_t, 8> ring;         // tiny: wraps all the time
    std::uint64_t next_in = 0, next_out = 0;
    while (next_out < 4'000'000) {
        while (ring.push(next_in)) ++next_in;  // fill until full: O(1) each
        if (!ring.full() || ring.front() != next_out) {
            std::cout << "FAIL: full() or front() is wrong at value " << next_out << "\n";
            return 1;
        }
        for (int i = 0; i < 5; ++i) {          // drain five: O(1) each
            auto v = ring.pop();
            if (!v || *v != next_out) std::cout << "FAIL: lost or reordered at value " << next_out << "\n";
            if (!v || *v != next_out) return 1;   // lost or reordered
            ++next_out;
        }
    }
    // 4 million values through 8 slots: each index wraps 500 000 times

    // drain what is left, still in order, then an empty ring must say so
    while (auto v = ring.pop()) {
        if (*v != next_out) {
            std::cout << "FAIL: reordered while draining at value " << next_out << "\n";
            return 1;
        }
        ++next_out;
    }
    if (next_out != next_in || !ring.empty() || ring.size() != 0 || ring.pop().has_value()) {
        std::cout << "FAIL: pushed " << next_in << ", popped " << next_out << ", size " << ring.size() << "\n";
        return 1;
    }

    std::cout << "pushed " << next_in << " values and popped " << next_out << " through " << ring.capacity()
              << " slots\n";
    std::cout << "every value came out once and in order; each index wrapped about " << next_in / ring.capacity()
              << " times\n";
    std::cout << "PASS\n";
    return 0;
}
