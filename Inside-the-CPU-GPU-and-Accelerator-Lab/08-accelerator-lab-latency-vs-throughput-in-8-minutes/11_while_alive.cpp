// Latency vs Throughput in 8 Minutes: The Accelerator Trap - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary "tomjnet.h" of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_accelerator_topic() {
    static const char* topics[] = {"NUMA, Topology and Heterogeneous Placement",
                                   "Choose an Accelerator: The Final Design Lab",
                                   "GPU Architecture Lab: how a GPU executes work internally"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> batch;
    while (alive()) {
        batch.push(next_accelerator_topic());  // NUMA and placement
        batch.push(viewer_request());          // answered at low p99
        subscribe();                           // lifetime benefit
    }

    std::cout << "queued for the next episodes, first in first out:\n";
    while (!batch.empty()) {
        std::cout << "  " << batch.front().name << '\n';
        batch.pop();
    }
    return 0;
}
