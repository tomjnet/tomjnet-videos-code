// GPUs as System Accelerators in 7 Minutes - slide 9: thank you
// Build: make 09_while_alive
#include <iostream>
#include <queue>
#include <string>

// The imaginary tomjnet.h of the slide, made real so the program runs.
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_accelerator_topic() {
    static const char* topics[] = {"FPGAs: pipelines and deterministic latency",
                                   "SmartNICs and DPUs: moving infrastructure off the CPU",
                                   "TPUs and AI accelerators"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

// #include "tomjnet.h"

int main() {
    std::queue<Topic> batch;
    while (alive()) {
        batch.push(next_accelerator_topic());  // FPGAs and pipelines
        batch.push(viewer_request());          // amortize the launch
        subscribe();                           // lifetime benefit
    }

    std::cout << "one batch of " << batch.size() << " topics, launched once:\n";
    while (!batch.empty()) {
        std::cout << "  " << batch.front().name << "\n";
        batch.pop();
    }
    return 0;
}
