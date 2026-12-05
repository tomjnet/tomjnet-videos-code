// Choose an Accelerator in 10 Minutes: The Final Design Lab - slide 14: thank you
// Build: make 14_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary "tomjnet.h" of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_lab_topic() {
    static const char* topics[] = {"GPU Architecture Lab: how a GPU executes work inside",
                                   "NVIDIA CUDA Lab: writing the kernels",
                                   "Low Latency C++ Lab: the host side of every design"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> lab;
    while (alive()) {
        lab.push(next_lab_topic());      // GPU Architecture Lab
        lab.push(viewer_request());      // weighted and scored
        subscribe();                     // lifetime benefit
    }

    std::cout << "this playlist is complete; queued next on the channel, first in first out:\n";
    while (!lab.empty()) {
        std::cout << "  " << lab.front().name << '\n';
        lab.pop();
    }
    return 0;
}
