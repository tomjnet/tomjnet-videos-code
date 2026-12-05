// Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump - slide 14: thank you
// Build: make 14_while_alive
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Episode { std::string name; };
struct Lab {
    std::vector<std::string> tools;
    int core = -1;
    int measured = 0;
    void pin_to_core(int c) { core = c; std::cout << "  pinned to core " << c << "\n"; }
    void measure(const Episode& e) { ++measured; std::cout << "  measured: " << e.name << "\n"; }
};
static Lab build_lab() {
    Lab lab;
    lab.tools = {"g++", "clang++", "perf", "objdump", "gdb", "taskset"};
    return lab;
}
static std::size_t episodes = 0;
static const char* const plan[] = {
    "The first benchmark", "Reading compiler output", "Cache, memory and data layout", "Branch prediction",
    "Why std::vector is fast", "Build a ring buffer", "Summary and next steps"};
static bool alive() { return episodes < 7; }                      // the seven episodes still to come, then the demo ends
static Episode next_episode() { return Episode{plan[episodes++]}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    Lab lab = build_lab();               // g++, clang++, perf
    lab.pin_to_core(2);                  // taskset -c 2
    while (alive()) {
        auto ep = next_episode();        // the first benchmark
        lab.measure(ep);                 // never guess
        subscribe();                     // lifetime benefit
    }

    std::cout << "tools in the lab: " << lab.tools.size() << ", core: " << lab.core
              << ", episodes measured: " << lab.measured << "\n";
    return 0;
}
