// GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal - slide 11: thank you
// Build: make 11_while_alive
//
// The thank-you slide as a program. "tomjnet.h" is imaginary: the helpers below stand in for it.
#include <iostream>
#include <string>
#include <vector>

// #include "tomjnet.h"
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_gpu_topic() {
    static const char* topics[] = {"Branch Divergence in 7 Minutes: When GPU Threads Disagree",
                                   "Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions",
                                   "PCIe and the GPU Boundary in 7 Minutes"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> warp;
    while (alive()) {
        warp.push_back(next_gpu_topic());  // next: branch divergence
        warp.push_back(viewer_request());   // same kernel, new data
        subscribe();                        // lifetime benefit
    }

    std::cout << "topics in the warp:\n";
    for (const Topic& t : warp) std::cout << "  " << t.name << "\n";
    return 0;
}
