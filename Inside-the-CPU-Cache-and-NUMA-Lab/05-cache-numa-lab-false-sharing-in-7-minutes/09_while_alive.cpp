// False Sharing in 7 Minutes: When Independent Threads Collide - slide 9: thank you
// Build: make 09_while_alive
#include <atomic>
#include <cstdint>
#include <iostream>
#include <string>

// The imaginary tomjnet.h of the slide.
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cache_numa_topic() {
    static const char* topics[] = {"TLBs, page walks and huge pages", "NUMA topology and memory placement",
                                   "CPU pinning and a complete latency experiment"};
    return Topic{topics[episodes++]};
}
static void watch(const Topic& t) { std::cout << "watching: " << t.name << "\n"; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    alignas(64) std::atomic<long> views{0};   // its own cache line
    while (alive()) {
        watch(next_cache_numa_topic());  // TLBs, page walks, huge pages
        ++views;                         // no neighbour, no bounce
        subscribe();                     // lifetime benefit
    }

    auto p = reinterpret_cast<std::uintptr_t>(&views);
    std::cout << "views = " << views << ", offset inside its cache line = " << p % 64 << "\n";
    return 0;
}
