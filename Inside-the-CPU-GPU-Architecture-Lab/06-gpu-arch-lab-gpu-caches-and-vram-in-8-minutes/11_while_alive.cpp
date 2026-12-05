// GPU Caches and VRAM in 8 Minutes - slide 11: thank you
// Build: make 11_while_alive
//
// The imaginary tomjnet.h of the slide, written out.
#include <deque>
#include <iostream>
#include <string>

// #include "tomjnet.h"
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_gpu_topic() {
    static const char* topics[] = {"GPU Scheduling and Latency Hiding in 8 Minutes",
                                   "GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal",
                                   "Branch Divergence in 7 Minutes: When GPU Threads Disagree"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::deque<Topic> vram;
    while (alive()) {
        vram.push_back(next_gpu_topic());  // next: latency hiding
        vram.push_back(viewer_request());  // sequential, one line
        subscribe();                       // lifetime benefit
    }

    std::cout << "queued in order, neighbours next to each other:\n";
    for (const Topic& t : vram) std::cout << "  " << t.name << "\n";
    return 0;
}
