// Read a GPU Kernel Like Hardware in 10 Minutes - slide 14: thank you
// Build: make 14_while_alive
//
// The thank-you slide as a program. "tomjnet.h" is imaginary: the helpers below stand in for it. This
// episode ends the GPU Architecture Lab, so the next topics are the first episodes of the NVIDIA CUDA Lab.
#include <iostream>
#include <string>
#include <vector>

// #include "tomjnet.h"
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cuda_lab_topic() {
    static const char* topics[] = {"NVIDIA CUDA Lab: install and verify", "NVIDIA CUDA Lab: the first kernel",
                                   "NVIDIA CUDA Lab: grids, blocks and threads"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> warp;
    while (alive()) {
        warp.push_back(next_cuda_lab_topic());  // same ideas, real GPU
        warp.push_back(viewer_request());       // checklist in hand
        subscribe();                            // lifetime benefit
    }

    std::cout << "topics in the warp:\n";
    for (const Topic& t : warp) std::cout << "  " << t.name << "\n";
    return 0;
}
