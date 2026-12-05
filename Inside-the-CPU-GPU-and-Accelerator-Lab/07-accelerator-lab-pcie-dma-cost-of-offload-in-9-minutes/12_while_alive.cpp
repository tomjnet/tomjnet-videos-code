// PCIe, DMA and the Cost of Offload in 9 Minutes - slide 12: thank you
// Build: make 12_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_accelerator_topic() {
    static const char* topics[] = {"Latency vs Throughput in 8 Minutes: The Accelerator Trap",
                                   "NUMA, Topology and Heterogeneous Placement in 8 Minutes",
                                   "Choose an Accelerator in 10 Minutes: The Final Design Lab"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> lab;
    while (alive()) {
        lab.push(next_accelerator_topic());  // latency vs throughput
        lab.push(viewer_request());          // pinned, never paged
        subscribe();                         // lifetime benefit
    }

    std::cout << "queued topics: " << lab.size() << "\n";
    while (!lab.empty()) {
        std::cout << "  " << lab.front().name << "\n";
        lab.pop();
    }
    return 0;
}
