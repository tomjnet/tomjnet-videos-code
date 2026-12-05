// NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary "tomjnet.h" of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_accelerator_topic() {
    static const char* topics[] = {"Choose an Accelerator: The Final Design Lab",
                                   "GPU Architecture Lab: how a GPU executes work inside",
                                   "NVIDIA CUDA Lab: writing the kernels"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> offload;
    while (alive()) {
        offload.push(next_accelerator_topic());  // choose the device
        offload.push(viewer_request());          // placed on your node
        subscribe();                             // lifetime benefit
    }

    std::cout << "queued for the next episodes, first in first out:\n";
    while (!offload.empty()) {
        std::cout << "  " << offload.front().name << '\n';
        offload.pop();
    }
    return 0;
}
