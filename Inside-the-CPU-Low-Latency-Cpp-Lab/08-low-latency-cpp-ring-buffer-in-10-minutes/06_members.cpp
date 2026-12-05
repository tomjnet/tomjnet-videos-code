// Build a Ring Buffer in C++: Low Latency Queue Basics - slide 6: the members
// Build: make 06_members
#include <array>
#include <cstddef>
#include <iostream>

template <class T, std::size_t N>
class RingBuffer {
    std::array<T, N> buf_{};   // N slots, contiguous, no heap
    std::size_t head_ = 0;     // index of the oldest element
    std::size_t tail_ = 0;     // index of the next free slot
    std::size_t count_ = 0;    // how many elements are stored
public:
    bool empty() const { return count_ == 0; }     // O(1)
    bool full() const { return count_ == N; }      // O(1)
    std::size_t size() const { return count_; }    // O(1)
    static constexpr std::size_t capacity() { return N; }

    // not on the slide: lets the sample show the private state and where the storage lives
    void describe(std::ostream& os) const {
        os << "  head_ = " << head_ << ", tail_ = " << tail_ << ", count_ = " << count_ << "\n";
        auto self = reinterpret_cast<const unsigned char*>(this);
        auto data = reinterpret_cast<const unsigned char*>(buf_.data());
        os << "  storage starts " << (data - self) << " bytes into the object: no pointer to the heap\n";
    }
};

int main() {
    RingBuffer<int, 8> ring;
    std::cout << "RingBuffer<int, 8>\n";
    std::cout << "  capacity() = " << ring.capacity() << " (a compile time constant)\n";
    std::cout << "  size() = " << ring.size() << ", empty() = " << (ring.empty() ? "true" : "false")
              << ", full() = " << (ring.full() ? "true" : "false") << "\n";
    ring.describe(std::cout);
    std::cout << "  sizeof = " << sizeof(ring) << " bytes: " << sizeof(int) * 8 << " of slots plus "
              << 3 * sizeof(std::size_t) << " of indices\n";

    static RingBuffer<double, 1024> big;        // a large ring goes in static storage, not on the stack
    std::cout << "RingBuffer<double, 1024>: sizeof = " << sizeof(big) << " bytes, size() = " << big.size() << "\n";
    return 0;
}
