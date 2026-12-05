// Build a Ring Buffer in C++: Low Latency Queue Basics - slide 14: thank you
// Build: make 14_while_alive
#include <array>
#include <cstddef>
#include <iostream>
#include <optional>
#include <string>

// the imaginary tomjnet.h of the slide
struct Episode { std::string name; };
static std::size_t episodes = 0;
static const char* const plan[] = {
    "Inside the CPU: What We Built in Low Latency C++ (the last episode)",
    "after the series: atomics and threads",
    "after the series: false sharing and memory ordering",
    "after the series: the single producer single consumer lock free queue"};
static bool alive() { return episodes < 4; }                      // four topics, then the demo ends
static Episode next_episode() { return Episode{plan[episodes++]}; }
static void measure(const Episode& e) { std::cout << "  measured: " << e.name << "\n"; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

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
    std::size_t size() const { return count_; }
};

int main() {
    RingBuffer<Episode, 16> lab;         // fixed capacity, no heap
    while (alive()) {
        lab.push(next_episode());        // O(1), never blocks
        measure(*lab.pop());             // O(1), never guess
        subscribe();                     // lifetime benefit
    }

    std::cout << "topics through the ring: " << episodes << ", left inside: " << lab.size() << "\n";
    return lab.size() == 0 ? 0 : 1;
}
