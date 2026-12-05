// Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly - slide 14: thank you
// Build: make 14_while_alive
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Episode { std::string name; };
static std::size_t episodes = 0;
static const char* const plan[] = {
    "Cache, memory and data layout", "Branch prediction", "Why std::vector is fast",
    "Build a ring buffer", "Summary and next steps"};
static bool alive() { return episodes < 5; }                      // the five episodes still to come
static Episode next_episode() { return Episode{plan[episodes++]}; }
static void inspect(const Episode& e) { std::cout << "  inspected: " << e.name << "\n"; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Episode> lab;
    lab.reserve(9);                      // no reallocation later
    const Episode* first = nullptr;
    while (alive()) {
        lab.push_back(next_episode());   // next: cache and memory
        inspect(lab.back());             // read the compiler output
        subscribe();                     // lifetime benefit
        if (!first) first = &lab.front();
    }

    std::cout << "episodes: " << lab.size() << ", capacity: " << lab.capacity() << "\n";
    std::cout << "first element never moved: " << (first == &lab.front() ? "true" : "false") << "\n";
    return 0;
}
