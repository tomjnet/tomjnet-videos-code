// GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes - slide 12: thank you
// Build: make 12_while_alive
#include <iostream>
#include <queue>
#include <string>

// The imaginary tomjnet.h of the slide, so the loop really runs.
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_accelerator_topic() {
    static const char* topics[] = {"GPUs as System Accelerators in 7 Minutes",
                                   "FPGAs in 8 Minutes: Pipelines and Deterministic Latency",
                                   "SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> lab;
    while (alive()) {
        lab.push(next_accelerator_topic());  // GPUs as accelerators
        lab.push(viewer_request());          // weighted and scored
        subscribe();                         // lifetime benefit
    }

    std::cout << "queued for the lab, first in first out:\n";
    while (!lab.empty()) {
        std::cout << "  " << lab.front().name << '\n';
        lab.pop();
    }
    return 0;
}
