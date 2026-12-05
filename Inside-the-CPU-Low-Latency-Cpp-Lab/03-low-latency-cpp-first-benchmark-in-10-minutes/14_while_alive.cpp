// My First C++ Performance Benchmark: Measure Before You Optimize - slide 14: thank you
// Build: make 14_while_alive
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Episode { std::string name; };
static std::size_t episodes = 0;
static const char* const plan[] = {
    "What low latency is", "The lab: GCC, Clang, perf, objdump", "The first benchmark",
    "Reading compiler output", "Cache, memory and data layout", "Branch prediction",
    "Why std::vector is fast", "Build a ring buffer", "Summary and next steps"};
static bool alive() { return episodes < 9; }                      // nine episodes, then the demo ends
static Episode next_episode() { return Episode{plan[episodes++]}; }
static void measure(const Episode& e) { std::cout << "  measured: " << e.name << "\n"; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Episode> lab;
    lab.reserve(9);                      // no reallocation later
    const Episode* first = nullptr;
    while (alive()) {
        lab.push_back(next_episode());   // O(1), contiguous
        measure(lab.back());             // never guess
        subscribe();                     // lifetime benefit
        if (!first) first = &lab.front();
    }

    std::cout << "episodes: " << lab.size() << ", capacity: " << lab.capacity() << "\n";
    std::cout << "first element never moved: " << (first == &lab.front() ? "true" : "false") << "\n";
    return 0;
}
