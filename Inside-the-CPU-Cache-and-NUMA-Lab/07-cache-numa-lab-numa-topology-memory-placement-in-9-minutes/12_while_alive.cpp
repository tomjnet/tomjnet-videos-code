// NUMA Topology and Memory Placement in 9 Minutes - slide 12: thank you
// Build: make 12_while_alive
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cpp_topic() {
    static const char* topics[] = {"CPU pinning with sched_setaffinity",
                                   "a complete latency experiment: p50, p99, p99.9",
                                   "the Scheduler and CPU Affinity Lab"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> local;                // first touched here
    while (alive()) {
        local.push_back(next_cpp_topic());   // CPU pinning is next
        local.push_back(viewer_request());   // stays on my node
        subscribe();                         // lifetime benefit
    }

    std::cout << "topics queued on my node:\n";
    for (const Topic& t : local) std::cout << "  " << t.name << '\n';
    return 0;
}
