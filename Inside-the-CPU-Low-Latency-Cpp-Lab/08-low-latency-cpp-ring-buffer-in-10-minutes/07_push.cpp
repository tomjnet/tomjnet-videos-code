// Build a Ring Buffer in C++: Low Latency Queue Basics - slide 7: push: never block, never allocate
// Build: make 07_push
#include <array>
#include <cstddef>
#include <iostream>

template <class T, std::size_t N>
class RingBuffer {
    std::array<T, N> buf_{};
    std::size_t head_ = 0;
    std::size_t tail_ = 0;
    std::size_t count_ = 0;
public:
    // O(1): one compare, one copy, two index updates, no allocation
    bool push(const T& value) {
        if (count_ == N) return false;   // full: never block, never grow
        buf_[tail_] = value;             // write at the tail
        tail_ = (tail_ + 1) % N;         // step, wrap to 0 after N - 1
        ++count_;
        return true;
    }

    std::size_t size() const { return count_; }
    // not on the slide: lets the sample print the slots and the indices
    void print(std::ostream& os) const {
        os << "  slots:";
        for (std::size_t i = 0; i < N; ++i) os << " " << buf_[i];
        os << "   head_ = " << head_ << ", tail_ = " << tail_ << ", count_ = " << count_ << "\n";
    }
};

int main() {
    RingBuffer<int, 4> ring;
    int dropped = 0;
    for (int tick = 101; tick <= 106; ++tick) {
        // the caller decides what a full queue means
        if (!ring.push(tick)) ++dropped;     // drop, count it, or back off
        std::cout << "push(" << tick << ")\n";
        ring.print(std::cout);
    }
    std::cout << "stored " << ring.size() << ", dropped " << dropped
              << ": the ring never grew and never blocked, the caller counted the drops\n";
    return (ring.size() == 4 && dropped == 2) ? 0 : 1;
}
