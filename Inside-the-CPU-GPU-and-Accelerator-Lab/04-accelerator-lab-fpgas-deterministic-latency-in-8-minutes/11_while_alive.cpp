// FPGAs in 8 Minutes: Pipelines and Deterministic Latency - slide 11: thank you
// Build: make 11_while_alive
#include <cstddef>
#include <iostream>
#include <queue>
#include <string>

// The imaginary tomjnet.h of the slide, written out so the program builds.
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_lab_topic() {
    static const char* topics[] = {"SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU",
                                   "TPUs and AI Accelerators in 7 Minutes",
                                   "PCIe, DMA and the Cost of Offload in 9 Minutes"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> pipeline;          // one stage per episode
    while (alive()) {
        pipeline.push(next_lab_topic()); // next: SmartNICs and DPUs
        pipeline.push(viewer_request()); // one item per clock
        subscribe();                     // deterministic benefit
    }

    std::cout << "\nthe pipeline holds " << pipeline.size() << " topics, first in, first out:\n";
    for (std::size_t i = 1; !pipeline.empty(); ++i) {
        std::cout << "  " << i << ". " << pipeline.front().name << '\n';
        pipeline.pop();
    }
    return 0;
}
