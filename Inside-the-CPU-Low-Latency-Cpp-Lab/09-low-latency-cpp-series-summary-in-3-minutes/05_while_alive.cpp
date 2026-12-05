// Inside the CPU: What We Built in Low Latency C++ - slide 5: thank you
// Build: make 05_while_alive
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static std::size_t steps = 0;
static const char* const plan[] = {
    "Atomics", "Threads", "False sharing", "Memory ordering", "Lock free structures",
    "SIMD", "NUMA", "Order books", "Market data parsers"};
static bool alive() { return steps < 9; }                         // nine next steps, then the demo ends
static Topic next_step() { return Topic{plan[steps++]}; }
static void measure(const Topic& t) { std::cout << "  to measure next: " << t.name << "\n"; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> next_series;
    next_series.reserve(9);              // you know why by now
    const Topic* first = nullptr;
    while (alive()) {
        next_series.push_back(next_step());  // atomics, threads, SIMD
        measure(next_series.back());     // never guess
        subscribe();                     // lifetime benefit
        if (!first) first = &next_series.front();
    }

    std::cout << "next steps: " << next_series.size() << ", capacity: " << next_series.capacity() << "\n";
    std::cout << "first element never moved: " << (first == &next_series.front() ? "true" : "false") << "\n";
    return 0;
}
