// Accelerators in 5 Minutes: Why the CPU Asks for Help - slide 7: thank you
// Build: make 07_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary "tomjnet.h" of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_accelerator_topic() {
    static const char* topics[] = {"GPU, FPGA, SmartNIC, DPU or TPU? Device Classes",
                                   "GPUs as System Accelerators",
                                   "FPGAs: Pipelines and Deterministic Latency"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> offload;
    while (alive()) {
        offload.push(next_accelerator_topic());  // GPU, FPGA, DPU, TPU
        offload.push(viewer_request());          // host orchestrates
        subscribe();                             // lifetime benefit
    }

    std::cout << "queued for the next episodes, first in first out:\n";
    while (!offload.empty()) {
        std::cout << "  " << offload.front().name << '\n';
        offload.pop();
    }
    return 0;
}
