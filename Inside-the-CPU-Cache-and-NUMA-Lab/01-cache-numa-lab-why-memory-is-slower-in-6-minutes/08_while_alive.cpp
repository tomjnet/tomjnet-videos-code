// Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes - slide 8: thank you
// Build: make 08_while_alive
#include <iostream>
#include <queue>
#include <string>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_lab_topic() {
    static const char* topics[] = {"L1, L2 and L3: the cache hierarchy", "Cache lines and locality",
                                   "Cache coherence and MESI"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::queue<Topic> lab;
    while (alive()) {
        lab.push(next_lab_topic());      // next: L1, L2 and L3
        lab.push(viewer_request());      // the comments are the backlog
        subscribe();                     // always a cache hit
    }

    std::cout << "the backlog of the Cache and NUMA Lab, in order:\n";
    while (!lab.empty()) {
        std::cout << "  " << lab.front().name << "\n";
        lab.pop();
    }
    return 0;
}
