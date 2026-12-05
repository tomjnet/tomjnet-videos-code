// TLBs, Page Walks and Huge Pages in 8 Minutes - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cpp_topic() {
    static const char* topics[] = {"NUMA topology and memory placement",
                                   "CPU pinning and a complete latency experiment",
                                   "Scheduler and CPU Affinity Lab"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> todo;
    while (alive()) {
        todo.push(next_cpp_topic());     // next: NUMA topology
        todo.push(viewer_request());     // your idea, same queue
        subscribe();                     // lifetime benefit
    }

    std::cout << "queued topics, first in first out:\n";
    while (!todo.empty()) {
        std::cout << "  " << todo.front().name << "\n";
        todo.pop();
    }
    return 0;
}
