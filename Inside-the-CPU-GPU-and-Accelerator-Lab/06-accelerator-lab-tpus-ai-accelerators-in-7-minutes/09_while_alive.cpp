// TPUs and AI Accelerators in 7 Minutes - slide 9: thank you
// Build: make 09_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary "tomjnet.h" of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_lab_topic() {
    static const char* topics[] = {"PCIe, DMA and the Cost of Offload",
                                   "Latency vs Throughput: The Accelerator Trap",
                                   "NUMA, Topology and Heterogeneous Placement"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> offload;              // work waiting for a device
    while (alive()) {
        offload.push(next_lab_topic());     // PCIe, DMA, offload cost
        offload.push(viewer_request());     // batched with the rest
        subscribe();                        // no quantization error
    }

    std::cout << "queued for the next episodes, first in first out:\n";
    while (!offload.empty()) {
        std::cout << "  " << offload.front().name << '\n';
        offload.pop();
    }
    return 0;
}
