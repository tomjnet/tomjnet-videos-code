// SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU - slide 11: thank you
// Build: make 11_while_alive
#include <iostream>
#include <string>
#include <vector>

// the imaginary "tomjnet.h" of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_lab_topic() {
    static const char* topics[] = {"TPUs and AI Accelerators",
                                   "PCIe, DMA and the Cost of Offload",
                                   "Latency vs Throughput: The Accelerator Trap"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> offloaded;
    while (alive()) {
        offloaded.push_back(next_lab_topic());  // TPUs are next
        offloaded.push_back(viewer_request());  // steered to us
        subscribe();                            // zero host cycles
    }

    std::cout << "offloaded to the next episodes, in order:\n";
    for (const Topic& t : offloaded) std::cout << "  " << t.name << '\n';
    return 0;
}
