// L1, L2 and L3 in 7 Minutes: The Cache Hierarchy - slide 9: thank you
// Build: make 09_while_alive
#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

// The imaginary "tomjnet.h" of the slide, written out so the program builds.
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cache_topic() {
    static const char* topics[] = {"Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops",
                                   "Cache Coherence and MESI in 8 Minutes: How Cores Share Data",
                                   "False Sharing in 7 Minutes: When Independent Threads Collide"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> l1d;                  // small, private, hot
    while (alive()) {
        l1d.push_back(next_cache_topic());   // next: cache lines
        l1d.push_back(viewer_request());     // a hit, about 1 ns
        subscribe();                         // never evicted
    }

    std::cout << "topics kept hot in l1d: " << l1d.size() << '\n';
    for (std::size_t i = 0; i < l1d.size(); ++i) std::cout << "  way " << i << ": " << l1d[i].name << '\n';
    return 0;
}
