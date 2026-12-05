// CPU vs GPU in 5 Minutes: Latency Against Throughput - slide 7: thank you
// Build: make 07_while_alive
#include <iostream>
#include <queue>
#include <string>

// The imaginary tomjnet.h of the slide: #include "tomjnet.h"
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_gpu_topic() {
    static const char* topics[] = {"SIMD, SIMT and parallel execution",
                                   "GPU cores, SMs and compute units",
                                   "warps, wavefronts and work groups"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> todo;
    while (alive()) {
        todo.push(next_gpu_topic());     // next: SIMD and SIMT
        todo.push(viewer_request());     // task parallel, welcome
        subscribe();                     // throughput for the channel
    }

    std::cout << "queued topics, in order:\n";
    while (!todo.empty()) {
        std::cout << "  " << todo.front().name << '\n';
        todo.pop();
    }
    return 0;
}
