// GPU Registers and Shared Memory in 8 Minutes - slide 11: thank you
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
    static const char* topics[] = {"GPU Caches and VRAM in 8 Minutes",
                                   "GPU Scheduling and Latency Hiding in 8 Minutes",
                                   "GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> tile;
    while (alive()) {
        tile.push_back(next_gpu_topic());  // next: caches and VRAM
        tile.push_back(viewer_request());  // load once, reuse
        subscribe();                       // lifetime benefit
    }

    std::cout << "topics in the tile:\n";
    for (const Topic& t : tile) std::cout << "  " << t.name << "\n";
    return 0;
}
