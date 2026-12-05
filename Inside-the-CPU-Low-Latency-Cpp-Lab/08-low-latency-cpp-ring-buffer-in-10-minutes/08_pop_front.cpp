// Build a Ring Buffer in C++: Low Latency Queue Basics - slide 8: pop and front
// Build: make 08_pop_front
#include <array>
#include <cstddef>
#include <iostream>
#include <optional>

template <class T, std::size_t N>
class RingBuffer {
    std::array<T, N> buf_{};
    std::size_t head_ = 0;
    std::size_t tail_ = 0;
    std::size_t count_ = 0;
public:
    bool push(const T& value) {
        if (count_ == N) return false;
        buf_[tail_] = value;
        tail_ = (tail_ + 1) % N;
        ++count_;
        return true;
    }

    // O(1): nothing shifts, the head index walks forward
    std::optional<T> pop() {
        if (count_ == 0) return std::nullopt;   // empty: no value
        T value = buf_[head_];                  // read at the head
        head_ = (head_ + 1) % N;                // same wrap as push
        --count_;
        return value;
    }

    // O(1): the oldest element, not removed; precondition: not empty
    const T& front() const { return buf_[head_]; }

    // not on the slide: the other signature the video mentions, a bool and an out parameter
    bool pop(T& out) {
        if (count_ == 0) return false;
        out = buf_[head_];
        head_ = (head_ + 1) % N;
        --count_;
        return true;
    }

    bool empty() const { return count_ == 0; }
    std::size_t size() const { return count_; }
};

int main() {
    RingBuffer<int, 4> ring;
    for (int v : {10, 20, 30, 40}) ring.push(v);
    bool ok = true;

    std::cout << "front() = " << ring.front() << ", size() = " << ring.size() << " (front does not remove)\n";
    ok = ok && ring.front() == 10 && ring.size() == 4;

    auto a = ring.pop();
    auto b = ring.pop();
    if (a && b) std::cout << "pop() = " << *a << ", pop() = " << *b << ": first in, first out\n";
    ok = ok && a && b && *a == 10 && *b == 20;

    ring.push(50);                              // lands in slot 0: the tail wrapped
    ring.push(60);                              // slot 1
    int out = 0;
    int expected = 30;
    std::cout << "the queue now spans the end of the array, and still comes out in order:";
    while (ring.pop(out)) {                     // the out parameter version
        std::cout << " " << out;
        ok = ok && out == expected;
        expected += 10;
    }
    std::cout << "\n";

    auto none = ring.pop();
    std::cout << "pop() on an empty ring: " << (none ? "a value" : "std::nullopt") << ", empty() = "
              << (ring.empty() ? "true" : "false") << "\n";
    ok = ok && !none && expected == 70;
    return ok ? 0 : 1;
}
