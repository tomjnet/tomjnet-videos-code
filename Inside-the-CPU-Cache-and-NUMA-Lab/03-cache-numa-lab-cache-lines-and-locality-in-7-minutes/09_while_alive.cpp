// Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops - slide 9: thank you
// Build: make 09_while_alive
#include <iostream>
#include <string>
#include <vector>

// the imaginary tomjnet.h of the slide
struct Topic { std::string name; };
static int episodes = 0;
static bool alive() { return episodes < 3; }                 // three episodes, then the demo ends
static Topic next_cache_topic() {
    static const char* topics[] = {"Cache Coherence and MESI", "False Sharing",
                                   "TLBs, Page Walks and Huge Pages"};
    return Topic{topics[episodes++]};
}
static Topic viewer_request() { return Topic{"viewer request #" + std::to_string(episodes)}; }
static void subscribe() { std::cout << "  subscribed to TomJNet\n"; }

int main() {
    std::vector<Topic> todo;                 // contiguous on purpose
    while (alive()) {
        todo.push_back(next_cache_topic());  // next: MESI
        todo.push_back(viewer_request());    // same cache line
        subscribe();                         // lifetime benefit
    }

    std::cout << "next in the Cache and NUMA Lab:\n";
    for (const Topic& t : todo) std::cout << "  " << t.name << "\n";
    std::cout << "sizeof(Topic) = " << sizeof(Topic) << " bytes: " << 64 / sizeof(Topic)
              << " Topic object(s) per 64 byte cache line on this toolchain\n";
    return 0;
}
